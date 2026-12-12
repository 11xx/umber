/* Tests for .umbf capture round-trip/validation, Vulkan compat_flags parity,
 * finer lens pass timestamps, per-kind telemetry, autopsy ablation, JSON and diff.
 * Usage: test_autopsy FONT.ttf SCRATCH_DIR [ICD_LIBRARY] */
#define _POSIX_C_SOURCE 200809L
#include "autopsy.h"
#include "backend.h"
#include "umber.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define RGBA(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)

_Static_assert(offsetof(umber_record, passes) < 512,
               "umber_record scalar prefix must remain compact when recording is off");

static void fill_img(uint8_t *buf, int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    for (int i = 0; i < w * h; i++) {
        buf[4 * i + 0] = r;
        buf[4 * i + 1] = g;
        buf[4 * i + 2] = b;
        buf[4 * i + 3] = 255;
    }
}

static uint64_t test_fnv1a64(const uint8_t *data, size_t n) {
    uint64_t h = UINT64_C(0xcbf29ce484222325);
    for (size_t i = 0; i < n; i++) {
        h = (h ^ data[i]) * UINT64_C(0x100000001b3);
    }
    return h;
}

static void put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

static void write_rehashed_umbf(const char *path, uint8_t *buf, size_t len) {
    assert(len >= 48);
    uint64_t hash = test_fnv1a64(buf + 48, len - 48);
    for (int i = 0; i < 8; i++) {
        buf[40 + i] = (uint8_t)((hash >> (8 * i)) & 0xffu);
    }
    FILE *fp = fopen(path, "wb");
    assert(fp != NULL && fwrite(buf, 1, len, fp) == len && fclose(fp) == 0);
}

static bool valid_utf8(const char *s) {
    const unsigned char *p = (const unsigned char *)s;
    while (*p != '\0') {
        if (*p < 0x80u) {
            p++;
        } else if ((*p & 0xe0u) == 0xc0u) {
            if ((p[1] & 0xc0u) != 0x80u) {
                return false;
            }
            p += 2;
        } else if ((*p & 0xf0u) == 0xe0u) {
            if ((p[1] & 0xc0u) != 0x80u || (p[2] & 0xc0u) != 0x80u) {
                return false;
            }
            p += 3;
        } else if ((*p & 0xf8u) == 0xf0u) {
            if ((p[1] & 0xc0u) != 0x80u || (p[2] & 0xc0u) != 0x80u || (p[3] & 0xc0u) != 0x80u) {
                return false;
            }
            p += 4;
        } else {
            return false;
        }
    }
    return true;
}

static void test_capture_roundtrip_and_validation(const char *font_path, const char *dir) {
    char path[512];
    snprintf(path, sizeof path, "%s/roundtrip.umbf", dir);
    char bad_path[512];
    snprintf(bad_path, sizeof bad_path, "%s/bad.umbf", dir);
    char why[256] = "";

    uint8_t img1[4 * 4 * 4], img2[8 * 8 * 4];
    fill_img(img1, 4, 4, 20, 180, 240);
    fill_img(img2, 8, 8, 240, 90, 40);
    umber_capture_image imgs[] = {
        {.ref = 1, .width = 4, .height = 4, .rgba = img1},
        {.ref = 2, .width = 8, .height = 8, .rgba = img2},
    };
    umber_capture_name names[] = {
        {1, "bg"},
        {2, "turned-card"},
        {3, "glass-bar"},
        {4, "label"},
    };
    int32_t clips[] = {8, 8, 280, 180};
    umber_lens lens = {
        .deviation = 8.0f,
        .reach = 6.0f,
        .band = 12.0f,
        .scatter = 1.5f,
        .vivid = 0.2f,
        .opacity = 1.0f,
        .tint = {1.0f, 1.0f, 1.0f, 0.25f},
        .backdrop = 5,
        .fallbacks = 1,
    };
    const char *hello = "Autopsy UTF-8 ok";
    umber_command cmds[] = {
        {.kind = UMBER_GRADIENT,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = 320,
         .h = 200,
         .colour = RGBA(20, 40, 90, 255),
         .colour2 = RGBA(90, 30, 70, 255),
         .p = {45.0f}},
        {.kind = UMBER_TURN, .element = 2, .x = 20, .y = 20, .w = 80, .h = 60, .p = {15.0f}, .ref = 2},
        {.kind = UMBER_FILL,
         .clip = 1,
         .element = 2,
         .x = 20,
         .y = 20,
         .w = 80,
         .h = 60,
         .radii = {8, 8, 8, 8},
         .colour = RGBA(210, 60, 60, 255)},
        {.kind = UMBER_BORDER,
         .clip = 1,
         .element = 2,
         .x = 20,
         .y = 20,
         .w = 80,
         .h = 60,
         .radii = {8, 8, 8, 8},
         .colour = RGBA(255, 255, 255, 220),
         .p = {2.0f}},
        {.kind = UMBER_IMAGE,
         .element = 2,
         .x = 120,
         .y = 20,
         .w = 40,
         .h = 40,
         .colour = RGBA(255, 255, 255, 255),
         .ref = 1},
        {.kind = UMBER_LENS, .element = 3, .x = 20, .y = 110, .w = 260, .h = 60, .radii = {12, 12, 12, 12}, .ref = 0},
        {.kind = UMBER_FILL,
         .element = 3,
         .x = 20,
         .y = 110,
         .w = 260,
         .h = 60,
         .radii = {12, 12, 12, 12},
         .colour = RGBA(40, 50, 70, 220)},
        {.kind = UMBER_TEXT,
         .element = 4,
         .x = 32,
         .y = 126,
         .w = 220,
         .h = 28,
         .colour = RGBA(255, 255, 255, 255),
         .p = {18.0f, 400.0f, 0.0f},
         .ref = 0,
         .length = (uint32_t)strlen(hello),
         .text = hello},
        {.kind = UMBER_PUNCH, .element = 4, .x = 290, .y = 170, .w = 20, .h = 20},
    };
    umber_frame frames[2] = {
        {.commands = cmds,
         .count = (uint32_t)(sizeof cmds / sizeof *cmds),
         .clips = clips,
         .clip_count = 1,
         .lenses = &lens,
         .lens_count = 1,
         .clear = RGBA(10, 14, 22, 255)},
        {.commands = cmds,
         .count = (uint32_t)(sizeof cmds / sizeof *cmds),
         .clips = clips,
         .clip_count = 1,
         .lenses = &lens,
         .lens_count = 1,
         .clear = RGBA(12, 16, 24, 255)},
    };
    umber_face face = {.path = font_path, .weight = 400, .family = 0, .group = 0};
    umber_capture src = {
        .width = 320,
        .height = 200,
        .faces = &face,
        .face_count = 1,
        .images = imgs,
        .image_count = 2,
        .names = names,
        .name_count = 4,
        .frames = frames,
        .frame_count = 2,
    };

    assert(umber_capture_write(path, &src, why, sizeof why) == 1);

    umber_capture loaded = {0};
    assert(umber_capture_read(path, &loaded, why, sizeof why) == 1);
    assert(loaded.width == 320 && loaded.height == 200);
    assert(loaded.face_count == 1 && loaded.faces[0].data != NULL && loaded.faces[0].size > 1000);
    assert(loaded.image_count == 2 && memcmp(loaded.images[0].rgba, img1, sizeof img1) == 0);
    assert(loaded.name_count == 4 && strcmp(loaded.names[2].name, "glass-bar") == 0);
    assert(loaded.frame_count == 2 && loaded.frames[0].count == frames[0].count);
    assert(memcmp(loaded.frames[0].commands[7].text, hello, strlen(hello)) == 0);
    umber_capture_free(&loaded);
    assert(loaded.owned == NULL && loaded.frame_count == 0);

    /* Writer validation: NULL arrays with nonzero counts and >512 MiB image rejected before alloc. */
    umber_capture null_arr = src;
    null_arr.faces = NULL;
    assert(umber_capture_write(bad_path, &null_arr, why, sizeof why) == 0);
    umber_capture null_img = src;
    null_img.images = NULL;
    assert(umber_capture_write(bad_path, &null_img, why, sizeof why) == 0);
    umber_frame null_cmds_fr = {.commands = NULL, .count = 1};
    umber_capture null_cmds = {.width = 64, .height = 64, .frames = &null_cmds_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &null_cmds, why, sizeof why) == 0);
    umber_capture_image huge_img = {.ref = 1, .width = 16384, .height = 16384, .rgba = img1};
    umber_frame empty_fr = {.clear = 0};
    umber_capture huge_cap = {
        .width = 64, .height = 64, .images = &huge_img, .image_count = 1, .frames = &empty_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &huge_cap, why, sizeof why) == 0 && strstr(why, "limit") != NULL);

    /* Writer rejects invalid command kinds (including 0), bad face metadata, lens/image/NaN/clip/span bugs. */
    umber_command bad_cmd = {.kind = 0, .w = 10, .h = 10};
    umber_frame bad_fr = {.commands = &bad_cmd, .count = 1};
    umber_capture bad_cap = {.width = 64, .height = 64, .frames = &bad_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &bad_cap, why, sizeof why) == 0);

    bad_cmd = (umber_command){.kind = 99, .w = 10, .h = 10};
    assert(umber_capture_write(bad_path, &bad_cap, why, sizeof why) == 0);

    umber_face bad_face = {.path = font_path, .weight = 400, .family = INT_MAX};
    umber_capture bad_face_cap = {
        .width = 64, .height = 64, .faces = &bad_face, .face_count = 1, .frames = &empty_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &bad_face_cap, why, sizeof why) == 0);
    bad_face.family = -1;
    assert(umber_capture_write(bad_path, &bad_face_cap, why, sizeof why) == 0);

    /* Path-backed font whose disk bytes push an otherwise-preflight-passing capture past 512 MiB is rejected. */
    umber_face path_face = {.path = font_path, .weight = 400, .family = 0};
    umber_capture_image near_limit_img = {.ref = 1, .width = 16384, .height = 8191, .rgba = img1};
    umber_capture over_path_cap = {
        .width = 64,
        .height = 64,
        .faces = &path_face,
        .face_count = 1,
        .images = &near_limit_img,
        .image_count = 1,
        .frames = &empty_fr,
        .frame_count = 1,
    };
    assert(umber_capture_write(bad_path, &over_path_cap, why, sizeof why) == 0 && strstr(why, "limit") != NULL);

    bad_cmd = (umber_command){.kind = UMBER_LENS, .w = 10, .h = 10, .ref = 0};
    assert(umber_capture_write(bad_path, &bad_cap, why, sizeof why) == 0);

    bad_cmd = (umber_command){.kind = UMBER_IMAGE, .w = 10, .h = 10, .ref = 7};
    assert(umber_capture_write(bad_path, &bad_cap, why, sizeof why) == 0);

    bad_cmd = (umber_command){.kind = UMBER_FILL, .x = NAN, .w = 10, .h = 10};
    assert(umber_capture_write(bad_path, &bad_cap, why, sizeof why) == 0);

    bad_cmd = (umber_command){.kind = UMBER_TURN, .w = 10, .h = 10, .ref = 5};
    assert(umber_capture_write(bad_path, &bad_cap, why, sizeof why) == 0);

    int32_t ov_clip[4] = {INT32_MAX - 2, 0, 100, 10};
    bad_cmd = (umber_command){.kind = UMBER_FILL, .clip = 1, .w = 10, .h = 10};
    bad_fr = (umber_frame){.commands = &bad_cmd, .count = 1, .clips = ov_clip, .clip_count = 1};
    assert(umber_capture_write(bad_path, &bad_cap, why, sizeof why) == 0);

    /* Checksum-valid reader negative fixtures (actually exercise structural & preflight validators). */
    FILE *fp = fopen(path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long sz = ftell(fp);
    assert(sz > 64);
    rewind(fp);
    uint8_t *raw = malloc((size_t)sz + 1);
    assert(raw != NULL && fread(raw, 1, (size_t)sz, fp) == (size_t)sz);
    fclose(fp);

    /* 1. Flipped bit fails checksum. */
    raw[sz - 5] ^= 0x40u;
    fp = fopen(bad_path, "wb");
    assert(fp != NULL && fwrite(raw, 1, (size_t)sz, fp) == (size_t)sz && fclose(fp) == 0);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "checksum") != NULL);
    raw[sz - 5] ^= 0x40u;

    /* 2. Checksum-valid truncated payload hits structural truncation (NOT checksum). */
    uint8_t *trunc = malloc((size_t)sz);
    assert(trunc != NULL);
    memcpy(trunc, raw, (size_t)(sz - 10));
    write_rehashed_umbf(bad_path, trunc, (size_t)(sz - 10));
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "checksum") == NULL);
    free(trunc);

    /* 3. Checksum-valid trailing byte hits trailing-bytes check (NOT checksum). */
    uint8_t *extra = malloc((size_t)sz + 1);
    assert(extra != NULL);
    memcpy(extra, raw, (size_t)sz);
    extra[sz] = 0xab;
    write_rehashed_umbf(bad_path, extra, (size_t)sz + 1);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "trailing") != NULL);
    free(extra);

    /* 4. Checksum-valid tiny file claiming 60000 frames rejected by preflight before alloc. */
    uint8_t tiny[68] = {0};
    memcpy(tiny, "UMBF", 4);
    put_le32(tiny + 4, 1);
    put_le32(tiny + 12, 64);
    put_le32(tiny + 16, 64);
    put_le32(tiny + 32, 60000);
    write_rehashed_umbf(bad_path, tiny, sizeof tiny);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "truncated") != NULL);

    /* 5. Checksum-valid single-command captures exercising reader's structural validators. */
    umber_command base_cmd = {.kind = UMBER_FILL, .w = 10, .h = 10};
    umber_frame single_fr = {.commands = &base_cmd, .count = 1};
    umber_capture single_cap = {.width = 64, .height = 64, .frames = &single_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &single_cap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long ssz = ftell(fp);
    assert(ssz == 48 + 20 + 76);
    rewind(fp);
    uint8_t sbuf[48 + 20 + 76];
    assert(fread(sbuf, 1, sizeof sbuf, fp) == sizeof sbuf);
    fclose(fp);

    /* 5a. Unknown command kind (offset 68 = cmd.kind). */
    uint8_t mut[sizeof sbuf];
    memcpy(mut, sbuf, sizeof sbuf);
    mut[68] = 77;
    mut[69] = 0;
    write_rehashed_umbf(bad_path, mut, sizeof mut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "kind") != NULL);

    /* 5b. Invalid lens index (UMBER_LENS with lens_count=0). */
    memcpy(mut, sbuf, sizeof sbuf);
    mut[68] = UMBER_LENS;
    write_rehashed_umbf(bad_path, mut, sizeof mut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "lens") != NULL);

    /* 5c. Missing image ref (UMBER_IMAGE ref=1 with image_count=0). */
    memcpy(mut, sbuf, sizeof sbuf);
    mut[68] = UMBER_IMAGE;
    put_le32(mut + 68 + 64, 1); /* cmd.ref */
    write_rehashed_umbf(bad_path, mut, sizeof mut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "image") != NULL);

    /* 5d. NaN coordinate (offset 68 + 8 = cmd.x). */
    memcpy(mut, sbuf, sizeof sbuf);
    put_le32(mut + 68 + 8, 0x7fc00000u);
    write_rehashed_umbf(bad_path, mut, sizeof mut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "geometry") != NULL);

    /* 5e. Out-of-bounds UMBER_TURN ref. */
    memcpy(mut, sbuf, sizeof sbuf);
    mut[68] = UMBER_TURN;
    put_le32(mut + 68 + 64, 5);
    write_rehashed_umbf(bad_path, mut, sizeof mut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "turn") != NULL);

    /* 5f. Zero command kind (UMBER_FILL == 1). */
    memcpy(mut, sbuf, sizeof sbuf);
    mut[68] = 0;
    mut[69] = 0;
    write_rehashed_umbf(bad_path, mut, sizeof mut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "kind") != NULL);

    /* 5g & 5h. Checksum-valid captures with face.family == INT32_MAX and face.family == -1 rejected. */
    uint8_t *fmut = malloc((size_t)sz);
    assert(fmut != NULL);
    memcpy(fmut, raw, (size_t)sz);
    /* Face 0 starts at offset 48: index(8), weight(4), family(4) -> family is at offset 60. */
    put_le32(fmut + 60, (uint32_t)INT32_MAX);
    write_rehashed_umbf(bad_path, fmut, (size_t)sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "face") != NULL);
    put_le32(fmut + 60, UINT32_MAX);
    write_rehashed_umbf(bad_path, fmut, (size_t)sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "face") != NULL);
    free(fmut);

    /* 5i. Invalid UTF-8 and embedded NUL element labels rejected at both capture write and capture read. */
    umber_capture_name bad_utf8_name = {.element = 1, .name = "bad\xfflabel"};
    umber_capture bad_name_cap = {
        .width = 64, .height = 64, .names = &bad_utf8_name, .name_count = 1, .frames = &empty_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &bad_name_cap, why, sizeof why) == 0 && strstr(why, "UTF-8") != NULL);

    umber_capture_name ok_name = {.element = 1, .name = "ab"};
    umber_capture ok_name_cap = {
        .width = 64, .height = 64, .names = &ok_name, .name_count = 1, .frames = &empty_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &ok_name_cap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long nsz = ftell(fp);
    assert(nsz == 48 + 10 + 20);
    rewind(fp);
    uint8_t nbuf[48 + 10 + 20];
    assert(fread(nbuf, 1, sizeof nbuf, fp) == sizeof nbuf);
    fclose(fp);
    /* Name bytes live at offsets 56 and 57 ("ab"). */
    nbuf[57] = 0xffu;
    write_rehashed_umbf(bad_path, nbuf, sizeof nbuf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "UTF-8") != NULL);
    nbuf[57] = 0x00u;
    write_rehashed_umbf(bad_path, nbuf, sizeof nbuf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "NUL") != NULL);

    /* 5j. Invalid UTF-8 in UMBER_TEXT rejected at both capture write and read; embedded NUL remains valid UTF-8. */
    umber_command bad_text_cmd = {.kind = UMBER_TEXT,
                                  .element = 1,
                                  .w = 100,
                                  .h = 20,
                                  .p = {14.0f, 400.0f, 0.0f},
                                  .length = 8,
                                  .text = "bad\xfftext"};
    umber_frame bad_text_fr = {.commands = &bad_text_cmd, .count = 1};
    umber_capture bad_text_cap = {.width = 64, .height = 64, .frames = &bad_text_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &bad_text_cap, why, sizeof why) == 0 && strstr(why, "UTF-8") != NULL);

    static const char NUL_TEXT[3] = {'a', '\0', 'b'};
    umber_command nul_text_cmd = {
        .kind = UMBER_TEXT, .element = 1, .w = 100, .h = 20, .p = {14.0f, 400.0f, 0.0f}, .length = 3, .text = NUL_TEXT};
    umber_frame nul_text_fr = {.commands = &nul_text_cmd, .count = 1};
    umber_capture nul_text_cap = {.width = 64, .height = 64, .frames = &nul_text_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &nul_text_cap, why, sizeof why) == 1);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 1);
    assert(loaded.frames[0].commands[0].length == 3 && memcmp(loaded.frames[0].commands[0].text, NUL_TEXT, 3) == 0);
    umber_capture_free(&loaded);

    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long tsz = ftell(fp);
    assert(tsz == 48 + 20 + 76 + 3);
    rewind(fp);
    uint8_t tbuf[48 + 20 + 76 + 3];
    assert(fread(tbuf, 1, sizeof tbuf, fp) == sizeof tbuf);
    fclose(fp);
    tbuf[sizeof tbuf - 2] = 0xffu;
    write_rehashed_umbf(bad_path, tbuf, sizeof tbuf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "UTF-8") != NULL);

    /* 5k. .umbf v1/v2 lens rim_curve compatibility: zero writes v1, non-zero writes v2 and round-trips cleanly. */
    umber_lens v1_lens = {.deviation = 6.0f,
                          .reach = 4.0f,
                          .band = 10.0f,
                          .scatter = 1.0f,
                          .vivid = 0.1f,
                          .opacity = 1.0f,
                          .tint = {1.0f, 1.0f, 1.0f, 0.2f},
                          .backdrop = 0,
                          .fallbacks = 0,
                          .rim_curve = 0.0f};
    umber_command lens_cmd = {
        .kind = UMBER_LENS, .element = 1, .x = 8, .y = 8, .w = 48, .h = 24, .radii = {12, 12, 12, 12}, .ref = 0};
    umber_frame lens_fr = {.commands = &lens_cmd, .count = 1, .lenses = &v1_lens, .lens_count = 1};
    umber_capture lens_cap = {.width = 64, .height = 64, .frames = &lens_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &lens_cap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL);
    uint8_t ver_hdr[8] = {0};
    assert(fread(ver_hdr, 1, sizeof ver_hdr, fp) == sizeof ver_hdr);
    fclose(fp);
    assert(ver_hdr[4] == 1u && ver_hdr[5] == 0u && ver_hdr[6] == 0u && ver_hdr[7] == 0u);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 1);
    assert(loaded.frames[0].lens_count == 1 && loaded.frames[0].lenses[0].rim_curve == 0.0f);
    umber_capture_free(&loaded);

    v1_lens.rim_curve = 0.75f;
    assert(umber_capture_write(bad_path, &lens_cap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL);
    assert(fread(ver_hdr, 1, sizeof ver_hdr, fp) == sizeof ver_hdr);
    fclose(fp);
    assert(ver_hdr[4] == 2u && ver_hdr[5] == 0u && ver_hdr[6] == 0u && ver_hdr[7] == 0u);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 1);
    assert(loaded.frames[0].lens_count == 1 && loaded.frames[0].lenses[0].rim_curve == 0.75f);
    umber_capture_free(&loaded);

    v1_lens.rim_curve = -0.1f;
    assert(umber_capture_write(bad_path, &lens_cap, why, sizeof why) == 0 && strstr(why, "lens") != NULL);
    v1_lens.rim_curve = 1.25f;
    assert(umber_capture_write(bad_path, &lens_cap, why, sizeof why) == 0 && strstr(why, "lens") != NULL);
    v1_lens.rim_curve = NAN;
    assert(umber_capture_write(bad_path, &lens_cap, why, sizeof why) == 0 && strstr(why, "lens") != NULL);

    /* 5l. Later-frame NULL lenses/commands rejected cleanly before any v2 inspection (no deref). */
    umber_frame late_null[2] = {
        {.commands = &base_cmd, .count = 1},
        {.lenses = NULL, .lens_count = 1},
    };
    umber_capture late_null_cap = {.width = 64, .height = 64, .frames = late_null, .frame_count = 2};
    assert(umber_capture_write(bad_path, &late_null_cap, why, sizeof why) == 0 && strstr(why, "frame 1") != NULL);
    late_null[1] = (umber_frame){.commands = NULL, .count = 1};
    assert(umber_capture_write(bad_path, &late_null_cap, why, sizeof why) == 0 && strstr(why, "frame 1") != NULL);

    /* 5m. Single-pass linear validation handles 4,096 frames cleanly. */
    enum { MANY_FRAMES = 4096 };
    umber_frame *many_frs = calloc(MANY_FRAMES, sizeof *many_frs);
    assert(many_frs != NULL);
    for (uint32_t i = 0; i < MANY_FRAMES; i++) {
        many_frs[i] = (umber_frame){.commands = &base_cmd, .count = 1};
    }
    umber_capture many_cap = {.width = 64, .height = 64, .frames = many_frs, .frame_count = MANY_FRAMES};
    assert(umber_capture_write(bad_path, &many_cap, why, sizeof why) == 1);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 1 && loaded.frame_count == MANY_FRAMES);
    umber_capture_free(&loaded);
    free(many_frs);

    /* 5n. Legacy v1 UMBER_BORDER keeps flat semantics; directional/specular borders write v2 and round-trip. */
    umber_command flat_bdr = {.kind = UMBER_BORDER,
                              .x = 0,
                              .y = 0,
                              .w = 32,
                              .h = 16,
                              .colour = RGBA(255, 0, 0, 255),
                              .colour2 = RGBA(0, 0, 0, 255),
                              .p = {3.0f, 0.0f, 0.0f, 0.0f}};
    umber_frame bdr_fr = {.commands = &flat_bdr, .count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_capture bdr_cap = {.width = 32, .height = 16, .frames = &bdr_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &bdr_cap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0 && ftell(fp) == 144);
    rewind(fp);
    uint8_t bbuf[144];
    assert(fread(bbuf, 1, sizeof bbuf, fp) == sizeof bbuf && fclose(fp) == 0);
    assert(bbuf[4] == 1u);
    /* Patch p[2] = 1.0f in the v1 file (offset 68 + 56 = 124) to emulate a legacy v1 file with unused p[2]. */
    put_le32(bbuf + 124, 0x3f800000u);
    write_rehashed_umbf(bad_path, bbuf, sizeof bbuf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 1);
    assert(loaded.frames[0].commands[0].p[1] == 0.0f && loaded.frames[0].commands[0].p[2] == 0.0f &&
           loaded.frames[0].commands[0].p[3] == 0.0f);

    umber_vulkan_options bopts = {.frames_in_flight = 1, .cpu = true, .validation = true};
    umber_backend *bb = umber_vulkan_open(&bopts, why, sizeof why);
    assert(bb != NULL);
    umber *bg = umber_open(bb, NULL, 0, why, sizeof why);
    umber_target *bt = umber_offscreen_target(bb, 32, 16, why, sizeof why);
    assert(bg != NULL && bt != NULL);
    uint8_t bpixels[32 * 16 * 4];
    umber_target_capture(bt);
    assert(umber_draw(bg, bt, &loaded.frames[0], NULL) && umber_target_read(bt, bpixels, sizeof bpixels));
    assert(bpixels[(1 * 32 + 30) * 4 + 0] == 255u && bpixels[(1 * 32 + 30) * 4 + 1] == 0u);
    umber_capture_free(&loaded);

    flat_bdr.p[2] = (float)UMBER_BORDER_GRADIENT;
    assert(umber_capture_write(bad_path, &bdr_cap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fread(ver_hdr, 1, sizeof ver_hdr, fp) == sizeof ver_hdr && fclose(fp) == 0);
    assert(ver_hdr[4] == 2u);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 1);
    assert(loaded.frames[0].commands[0].p[2] == (float)UMBER_BORDER_GRADIENT);
    umber_target_capture(bt);
    assert(umber_draw(bg, bt, &loaded.frames[0], NULL) && umber_target_read(bt, bpixels, sizeof bpixels));
    assert(bpixels[(1 * 32 + 30) * 4 + 0] < 40u);
    umber_capture_free(&loaded);

    flat_bdr.p[1] = 150.0f;
    flat_bdr.p[2] = (float)UMBER_BORDER_SPECULAR;
    flat_bdr.p[3] = 0.55f;
    assert(umber_capture_write(bad_path, &bdr_cap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fread(ver_hdr, 1, sizeof ver_hdr, fp) == sizeof ver_hdr && fclose(fp) == 0);
    assert(ver_hdr[4] == 2u);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 1);
    assert(loaded.frames[0].commands[0].p[1] == 150.0f &&
           loaded.frames[0].commands[0].p[2] == (float)UMBER_BORDER_SPECULAR &&
           loaded.frames[0].commands[0].p[3] == 0.55f);
    umber_capture_free(&loaded);
    umber_target_close(bt);
    umber_close(bg);
    umber_backend_close(bb);

    free(raw);
    puts("test_capture_roundtrip_and_validation OK");
}

static void test_recording_off_and_pixel_accuracy(const char *font_path) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2, .validation = true, .cpu = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    /* Direct core/text validation rejects unsafe face.family values before touching FT_Face or overflowing. */
    umber_face bad_hi = {.path = font_path, .weight = 400, .family = INT_MAX};
    umber_face bad_lo = {.path = font_path, .weight = 400, .family = -1};
    assert(umber_open(b, &bad_hi, 1, why, sizeof why) == NULL);
    assert(umber_open(b, &bad_lo, 1, why, sizeof why) == NULL);

    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL);

    /* 1. Recording off leaves kind_instances, kind_pixels and pass_count zero. */
    int32_t clip[4] = {1, 0, 4097, 4097};
    umber_command cmd = {.kind = UMBER_FILL,
                         .clip = 1,
                         .element = 1,
                         .x = 1,
                         .y = 0,
                         .w = 4097.0f,
                         .h = 4097.0f,
                         .colour = RGBA(255, 0, 0, 255)};
    umber_frame fr = {.commands = &cmd, .count = 1, .clips = clip, .clip_count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_recording(g, 0);
    assert(umber_draw(g, t, &fr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(rec->instances == 1 && rec->pass_count == 0 && (rec->flags & UMBER_RECORD_GPU_TIMED) != 0);
    for (int k = 0; k < UMBER_STAT_KINDS; k++) {
        assert(rec->kind_instances[k] == 0 && rec->kind_pixels[k] == 0);
    }

    /* 2. Exact 64-bit integer pixel area AND umber_finish(g, NULL) populates caller's record with GPU passes/time. */
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_PASSES | UMBER_RECORD_KINDS);
    assert(umber_draw(g, t, &fr, rec) == 1 && umber_finish(g, NULL) == 1);
    assert((rec->flags & UMBER_RECORD_GPU_TIMED) != 0 && rec->gpu_ns > 0 && rec->pass_count > 0);
    assert(rec->kind_instances[UMBER_STAT_FILL] == 1);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == UINT64_C(16785409));
    assert(rec->element_count == 1 && rec->elements[0].pixels == UINT64_C(16785409));

    /* 3. Detaching a record via umber_forget_record before freeing leaves umber_finish(g, NULL) safe. */
    umber_forget_record(g, rec);
    free(rec);
    assert(umber_finish(g, NULL) == 1);

    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    puts("test_recording_off_and_pixel_accuracy OK");
}

static void render_profile(const char *font_path, uint32_t compat_flags, const char *expect_desc, uint8_t *rgba_out,
                           uint32_t *draws_out) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .validation = true,
        .cpu = true,
        .cpu_lenses = true,
        .compat_flags = compat_flags,
    };
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    if (b == NULL) {
        fprintf(stderr, "umber_vulkan_open compat=0x%x failed: %s\n", compat_flags, why);
        exit(1);
    }
    const char *desc = umber_vulkan_describe(b);
    assert(strstr(desc, expect_desc) != NULL);
    umber_face face = {.path = font_path, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 200, 120, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_PASSES | UMBER_RECORD_LENSES | UMBER_RECORD_KINDS);

    enum { BASE_CMDS = 8, IMGS = 19 };
    umber_command cmds[BASE_CMDS + IMGS] = {
        {.kind = UMBER_GRADIENT,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = 200,
         .h = 120,
         .colour = RGBA(30, 50, 120, 255),
         .colour2 = RGBA(180, 70, 50, 255),
         .p = {30.0f}},
        {.kind = UMBER_SHADOW,
         .element = 2,
         .x = 16,
         .y = 14,
         .w = 80,
         .h = 44,
         .radii = {8, 8, 8, 8},
         .colour = RGBA(0, 0, 0, 140),
         .p = {10.0f}},
        {.kind = UMBER_FILL,
         .element = 2,
         .x = 16,
         .y = 14,
         .w = 80,
         .h = 44,
         .radii = {8, 8, 8, 8},
         .colour = RGBA(240, 244, 250, 255)},
        {.kind = UMBER_BORDER,
         .element = 2,
         .x = 16,
         .y = 14,
         .w = 80,
         .h = 44,
         .radii = {8, 8, 8, 8},
         .colour = RGBA(20, 40, 80, 255),
         .p = {2.0f}},
        {.kind = UMBER_LENS, .element = 3, .x = 108, .y = 14, .w = 78, .h = 48, .radii = {10, 10, 10, 10}, .ref = 0},
        {.kind = UMBER_FILL, .element = 3, .x = 108, .y = 14, .w = 78, .h = 48, .colour = RGBA(255, 0, 255, 255)},
        {.kind = UMBER_TEXT,
         .element = 4,
         .x = 24,
         .y = 26,
         .w = 70,
         .h = 24,
         .colour = RGBA(16, 22, 34, 255),
         .p = {16.0f, 400.0f, 0.0f},
         .length = 4,
         .text = "Vk11"},
        {.kind = UMBER_PUNCH, .element = 5, .x = 176, .y = 92, .w = 16, .h = 16},
    };
    for (int i = 0; i < IMGS; i++) {
        uint8_t px[4] = {(uint8_t)(30 + i * 9), (uint8_t)(220 - i * 8), 90, 255};
        assert(umber_image(g, (uint32_t)(i + 1), 1, 1, px) == 1);
        cmds[BASE_CMDS + i] = (umber_command){.kind = UMBER_IMAGE,
                                              .element = 6,
                                              .x = (float)(4 + i * 9),
                                              .y = 76,
                                              .w = 7,
                                              .h = 10,
                                              .colour = UINT32_MAX,
                                              .ref = (uint32_t)(i + 1)};
    }
    umber_lens lens = {.deviation = 6.0f,
                       .reach = 5.0f,
                       .band = 10.0f,
                       .scatter = 1.0f,
                       .vivid = 0.1f,
                       .opacity = 1.0f,
                       .tint = {1.0f, 1.0f, 1.0f, 0.22f},
                       .backdrop = 4,
                       .fallbacks = 1};
    umber_frame frame = {
        .commands = cmds, .count = BASE_CMDS + IMGS, .lenses = &lens, .lens_count = 1, .clear = RGBA(10, 14, 20, 255)};

    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, rec) == 1 && umber_finish(g, rec) == 1);

    unsigned lens_mask = 0;
    for (uint32_t p = 0; p < rec->pass_count; p++) {
        if (rec->passes[p].element == 3) {
            if (strcmp(rec->passes[p].name, "lens-down") == 0) {
                lens_mask |= 1u;
            } else if (strcmp(rec->passes[p].name, "lens-blur-x") == 0) {
                lens_mask |= 2u;
            } else if (strcmp(rec->passes[p].name, "lens-blur-y") == 0) {
                lens_mask |= 4u;
            }
        }
    }
    assert(lens_mask == 7u);
    if (draws_out != NULL) {
        *draws_out = rec->draws;
    }
    if (rgba_out != NULL) {
        assert(umber_target_read(t, rgba_out, 200u * 120u * 4u) == 1);
    }

    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_compat_profiles_and_parity(const char *font_path) {
    uint8_t *px13 = calloc(200u * 120u * 4u, 1);
    uint8_t *px11 = calloc(200u * 120u * 4u, 1);
    assert(px13 != NULL && px11 != NULL);
    uint32_t draws13 = 0, draws11 = 0;

    render_profile(font_path, 0, "rendering=dynamic sync=sync2 textures=bindless lens_descriptors=push", px13,
                   &draws13);
    render_profile(font_path, UMBER_VULKAN_COMPAT_VK11,
                   "rendering=renderpass sync=legacy textures=paged lens_descriptors=sets", px11, &draws11);
    assert(draws11 > draws13);
    for (size_t i = 0; i < 200u * 120u * 4u; i++) {
        assert(abs((int)px13[i] - (int)px11[i]) <= 1);
    }

    render_profile(font_path, UMBER_VULKAN_COMPAT_RENDERPASS,
                   "rendering=renderpass sync=sync2 textures=bindless lens_descriptors=push", NULL, NULL);
    render_profile(font_path, UMBER_VULKAN_COMPAT_LEGACY_SYNC,
                   "rendering=dynamic sync=legacy textures=bindless lens_descriptors=push", NULL, NULL);
    render_profile(font_path, UMBER_VULKAN_COMPAT_PAGED_TEXTURES,
                   "rendering=dynamic sync=sync2 textures=paged lens_descriptors=push", NULL, NULL);
    render_profile(font_path, UMBER_VULKAN_COMPAT_LENS_SETS,
                   "rendering=dynamic sync=sync2 textures=bindless lens_descriptors=sets", NULL, NULL);

    free(px13);
    free(px11);
    puts("test_compat_profiles_and_parity OK");
}

/* Pass-through Vulkan spy backend that reads back RGBA pixels of non-empty draws on the watched
 * target inside umber_autopsy_run so tests assert byte-for-byte equality against direct umber_draw. */
typedef struct vk_spy_backend {
    umber_backend base;
    umber_backend *real;
    umber_target *watch_target;
    uint8_t *last_rgba;
    size_t px_bytes;
    bool capture_next;
    bool captured_any;
} vk_spy_backend;

typedef struct vk_spy_target {
    umber_target base;
    umber_target *real;
} vk_spy_target;

static int spy_image(umber_backend *b, uint32_t slot, int w, int h, const uint8_t *rgba) {
    vk_spy_backend *s = (vk_spy_backend *)b;
    return s->real->ops->image(s->real, slot, w, h, rgba);
}
static void spy_drop_image(umber_backend *b, uint32_t slot) {
    vk_spy_backend *s = (vk_spy_backend *)b;
    s->real->ops->drop_image(s->real, slot);
}
static umber_target *spy_offscreen(umber_backend *b, int w, int h, int bg, char *why, size_t why_size) {
    vk_spy_backend *s = (vk_spy_backend *)b;
    umber_target *rt = s->real->ops->offscreen(s->real, w, h, bg, why, why_size);
    if (rt == NULL) {
        return NULL;
    }
    vk_spy_target *st = calloc(1, sizeof *st);
    assert(st != NULL);
    st->base.backend = b;
    st->base.background = bg;
    st->real = rt;
    return &st->base;
}
static int spy_resize(umber_target *t, int w, int h) {
    vk_spy_target *st = (vk_spy_target *)t;
    return st->real->backend->ops->resize(st->real, w, h);
}
static void spy_size(const umber_target *t, int *w, int *h) {
    const vk_spy_target *st = (const vk_spy_target *)t;
    st->real->backend->ops->size(st->real, w, h);
}
static void spy_capture(umber_target *t) {
    vk_spy_target *st = (vk_spy_target *)t;
    st->real->backend->ops->capture(st->real);
}
static int spy_captured(const umber_target *t, int *w, int *h) {
    const vk_spy_target *st = (const vk_spy_target *)t;
    return st->real->backend->ops->captured(st->real, w, h);
}
static int spy_read(umber_target *t, uint8_t *rgba, size_t cap) {
    vk_spy_target *st = (vk_spy_target *)t;
    return st->real->backend->ops->read(st->real, rgba, cap);
}
static int spy_done(umber_target *t) {
    vk_spy_target *st = (vk_spy_target *)t;
    return st->real->backend->ops->done(st->real);
}
static int spy_ready(umber_target *t) {
    vk_spy_target *st = (vk_spy_target *)t;
    return st->real->backend->ops->ready(st->real);
}
static void spy_close_target(umber_target *t) {
    vk_spy_target *st = (vk_spy_target *)t;
    st->real->backend->ops->close_target(st->real);
    free(st);
}
static int spy_frame(umber_backend *b, umber_target *t, const umber_plan *plan, umber_record *rec) {
    vk_spy_backend *s = (vk_spy_backend *)b;
    vk_spy_target *st = (vk_spy_target *)t;
    if (plan->instance_count > 0 && st->real == s->watch_target && s->last_rgba != NULL) {
        s->real->ops->capture(st->real);
        s->capture_next = true;
    }
    int res = s->real->ops->frame(s->real, st->real, plan, rec);
    s->base.no_lenses = s->real->no_lenses;
    s->base.max_render_width = s->real->max_render_width;
    s->base.max_render_height = s->real->max_render_height;
    return res;
}
static int spy_apart(umber_backend *b) {
    return ((vk_spy_backend *)b)->real->ops->apart(((vk_spy_backend *)b)->real);
}
static int spy_lost(umber_backend *b) {
    return ((vk_spy_backend *)b)->real->ops->lost(((vk_spy_backend *)b)->real);
}
static int spy_finish(umber_backend *b, umber_record *rec) {
    vk_spy_backend *s = (vk_spy_backend *)b;
    int ok = s->real->ops->finish(s->real, rec);
    if (ok && s->capture_next) {
        s->capture_next = false;
        assert(s->real->ops->read(s->watch_target, s->last_rgba, s->px_bytes) == 1);
        s->captured_any = true;
    }
    return ok;
}
static int spy_prepare(umber_backend *b, const umber_plan *plan) {
    vk_spy_backend *s = (vk_spy_backend *)b;
    return s->real->ops->prepare(s->real, plan);
}
static uint64_t spy_memory(umber_backend *b) {
    return ((vk_spy_backend *)b)->real->ops->memory(((vk_spy_backend *)b)->real);
}
static const char *spy_error(umber_backend *b) {
    return ((vk_spy_backend *)b)->real->ops->error(((vk_spy_backend *)b)->real);
}
static void spy_destroy(umber_backend *b) {
    free(b);
}

static const umber_backend_ops SPY_OPS = {
    .image = spy_image,
    .drop_image = spy_drop_image,
    .offscreen = spy_offscreen,
    .resize = spy_resize,
    .size = spy_size,
    .capture = spy_capture,
    .captured = spy_captured,
    .read = spy_read,
    .done = spy_done,
    .close_target = spy_close_target,
    .frame = spy_frame,
    .apart = spy_apart,
    .lost = spy_lost,
    .ready = spy_ready,
    .finish = spy_finish,
    .prepare = spy_prepare,
    .memory = spy_memory,
    .error = spy_error,
    .destroy = spy_destroy,
};

static void run_spy_pixel_check(bool cpu_lenses, umber_glass glass, const umber_frame *ref_fr, const umber_capture *cap,
                                const umber_autopsy_filter *flt, uint32_t expect_lenses, uint32_t expect_fallbacks) {
    char why[512] = "";
    umber_vulkan_options vopts = {.frames_in_flight = 2, .validation = true, .cpu = true, .cpu_lenses = cpu_lenses};
    umber_backend *real = umber_vulkan_open(&vopts, why, sizeof why);
    assert(real != NULL);
    size_t px_bytes = (size_t)cap->width * (size_t)cap->height * 4u;
    uint8_t *ref_px = calloc(px_bytes, 1);
    uint8_t *spy_px = calloc(px_bytes, 1);
    assert(ref_px != NULL && spy_px != NULL);

    vk_spy_backend *spy = calloc(1, sizeof *spy);
    assert(spy != NULL);
    spy->base.ops = &SPY_OPS;
    spy->base.no_lenses = real->no_lenses;
    spy->base.max_render_width = real->max_render_width;
    spy->base.max_render_height = real->max_render_height;
    spy->real = real;
    spy->last_rgba = spy_px;
    spy->px_bytes = px_bytes;

    umber *g = umber_open(&spy->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&spy->base, cap->width, cap->height, why, sizeof why);
    assert(g != NULL && t != NULL);
    spy->watch_target = ((vk_spy_target *)t)->real;

    /* 1. Direct reference render of ref_fr. */
    umber_glass_mode(g, glass);
    spy->captured_any = false;
    assert(umber_draw(g, t, ref_fr, NULL) == 1 && umber_finish(g, NULL) == 1);
    assert(spy->captured_any);
    memcpy(ref_px, spy_px, px_bytes);

    /* 2. Profiler render via umber_autopsy_run; spy captures actual submitted non-empty frame pixels. */
    memset(spy_px, 0, px_bytes);
    spy->captured_any = false;
    umber_autopsy_options aopts = {
        .rounds = 1,
        .warmup = 0,
        .warmup_disabled = true,
        .no_primitives = true,
        .no_elements = true,
        .glass = glass,
        .filter = flt != NULL ? *flt : (umber_autopsy_filter){0},
    };
    umber_autopsy_report rep = {0};
    assert(umber_autopsy_run(g, t, cap, &aopts, &rep, why, sizeof why) == 1);
    assert(spy->captured_any);
    assert(rep.full.lenses == expect_lenses && rep.full.lens_fallbacks == expect_fallbacks);
    assert(memcmp(spy_px, ref_px, px_bytes) == 0);
    umber_autopsy_free(&rep);

    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(real, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&spy->base);
    umber_backend_close(real);
    free(ref_px);
    free(spy_px);
}

/* Regression tests for TURN + LENS fallback parity under direct Vulkan pixel readback:
 * unfiltered, no-op filter on no-glass & budget-fallback backends, active filter, lens ablation,
 * and zero phantom primitive ablations on TURN, LENS, TURN, FILL. */
static void test_turn_lens_fallback_pixel_parity(void) {
    umber_lens lens = {.deviation = 4.0f,
                       .reach = 3.0f,
                       .band = 6.0f,
                       .scatter = 1.0f,
                       .opacity = 1.0f,
                       .tint = {1.0f, 1.0f, 1.0f, 0.25f},
                       .backdrop = 1,
                       .fallbacks = 1};
    umber_command base4[4] = {
        {.kind = UMBER_TURN, .element = 1, .x = 64, .y = 28, .w = 32, .h = 32, .p = {30.0f}, .ref = 3},
        {.kind = UMBER_LENS, .element = 2, .x = 8, .y = 8, .w = 36, .h = 36, .ref = 0},
        {.kind = UMBER_TURN, .element = 2, .x = 64, .y = 28, .w = 32, .h = 32, .p = {-35.0f}, .ref = 1},
        {.kind = UMBER_FILL, .element = 3, .x = 64, .y = 28, .w = 32, .h = 32, .colour = RGBA(240, 60, 40, 255)},
    };
    umber_command with5[5];
    memcpy(with5, base4, sizeof base4);
    with5[4] = (umber_command){
        .kind = UMBER_FILL, .element = 99, .x = 0, .y = 0, .w = 4, .h = 4, .colour = RGBA(0, 0, 255, 255)};
    umber_frame fr4 = {.commands = base4, .count = 4, .lenses = &lens, .lens_count = 1, .clear = RGBA(12, 16, 24, 255)};
    umber_frame fr5 = {.commands = with5, .count = 5, .lenses = &lens, .lens_count = 1, .clear = RGBA(12, 16, 24, 255)};
    umber_capture cap4 = {.width = 128, .height = 96, .frames = &fr4, .frame_count = 1};
    umber_capture cap5 = {.width = 128, .height = 96, .frames = &fr5, .frame_count = 1};

    /* Budget-fallback fixture: 3000x3000 lens at deviation=1 exceeds 128 MiB LENS_BUDGET -> falls back on glass Vulkan.
     */
    umber_lens huge_lens = {
        .deviation = 1.0f, .opacity = 1.0f, .tint = {1.0f, 1.0f, 1.0f, 0.25f}, .backdrop = 1, .fallbacks = 1};
    umber_command bud4[4] = {
        {.kind = UMBER_TURN, .element = 1, .x = 64, .y = 28, .w = 32, .h = 32, .p = {30.0f}, .ref = 3},
        {.kind = UMBER_LENS, .element = 2, .x = 0, .y = 0, .w = 3000, .h = 3000, .ref = 0},
        {.kind = UMBER_TURN, .element = 2, .x = 64, .y = 28, .w = 32, .h = 32, .p = {-35.0f}, .ref = 1},
        {.kind = UMBER_FILL, .element = 3, .x = 64, .y = 28, .w = 32, .h = 32, .colour = RGBA(240, 60, 40, 255)},
    };
    umber_command bud5[5];
    memcpy(bud5, bud4, sizeof bud4);
    bud5[4] = with5[4];
    umber_frame bfr4 = {
        .commands = bud4, .count = 4, .lenses = &huge_lens, .lens_count = 1, .clear = RGBA(12, 16, 24, 255)};
    umber_frame bfr5 = {
        .commands = bud5, .count = 5, .lenses = &huge_lens, .lens_count = 1, .clear = RGBA(12, 16, 24, 255)};
    umber_capture bcap4 = {.width = 128, .height = 96, .frames = &bfr4, .frame_count = 1};
    umber_capture bcap5 = {.width = 128, .height = 96, .frames = &bfr5, .frame_count = 1};

    uint32_t absent_id = 99999;
    uint32_t drop99 = 99;
    umber_autopsy_filter noop_flt = {.without_elements = &absent_id, .without_element_count = 1};
    umber_autopsy_filter drop99_flt = {.without_elements = &drop99, .without_element_count = 1};
    umber_autopsy_filter nolens_flt = {.without_kinds = 1u << UMBER_LENS};

    /* 1. Unfiltered baselines (glass & fallback). */
    run_spy_pixel_check(true, UMBER_GLASS_FULL, &fr4, &cap4, NULL, 1, 0);
    run_spy_pixel_check(true, UMBER_GLASS_FALLBACK, &fr4, &cap4, NULL, 0, 1);

    /* 2. No-op filter on BOTH no-glass Vulkan backend AND budget-fallback Vulkan fixture. */
    run_spy_pixel_check(false, UMBER_GLASS_FULL, &fr4, &cap4, &noop_flt, 0, 1);
    run_spy_pixel_check(true, UMBER_GLASS_FULL, &bfr4, &bcap4, &noop_flt, 0, 1);

    /* 3. Active filter removing elem 99 preserves exact pixels in glass, fallback, no-glass, and budget-fallback. */
    run_spy_pixel_check(true, UMBER_GLASS_FULL, &fr4, &cap5, &drop99_flt, 1, 0);
    run_spy_pixel_check(true, UMBER_GLASS_FALLBACK, &fr4, &cap5, &drop99_flt, 0, 1);
    run_spy_pixel_check(false, UMBER_GLASS_FULL, &fr4, &cap5, &drop99_flt, 0, 1);
    run_spy_pixel_check(true, UMBER_GLASS_FULL, &bfr4, &bcap5, &drop99_flt, 0, 1);

    /* 4. Ablating lens keeps outer +30 turn and never resurrects fallback -35 turn. */
    umber_command no_lens_ref[2] = {
        {.kind = UMBER_TURN, .element = 1, .x = 64, .y = 28, .w = 32, .h = 32, .p = {30.0f}, .ref = 1},
        {.kind = UMBER_FILL, .element = 3, .x = 64, .y = 28, .w = 32, .h = 32, .colour = RGBA(240, 60, 40, 255)},
    };
    umber_frame fr_nolens = {.commands = no_lens_ref, .count = 2, .clear = RGBA(12, 16, 24, 255)};
    run_spy_pixel_check(true, UMBER_GLASS_FULL, &fr_nolens, &cap4, &nolens_flt, 0, 0);

    /* 5. TURN, LENS, TURN, FILL produces only lens and fill primitive ablations (never absent kinds). */
    char why[512] = "";
    umber_vulkan_options vopts = {.frames_in_flight = 2, .validation = true, .cpu = true, .cpu_lenses = true};
    umber_backend *b = umber_vulkan_open(&vopts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 128, 96, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_autopsy_options popts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .no_elements = true, .glass = UMBER_GLASS_FULL};
    umber_autopsy_report rep = {0};
    assert(umber_autopsy_run(g, t, &cap4, &popts, &rep, why, sizeof why) == 1);
    assert(rep.primitive_count == 2);
    for (uint32_t i = 0; i < rep.primitive_count; i++) {
        assert(rep.primitives[i].kind == UMBER_LENS || rep.primitives[i].kind == UMBER_FILL);
    }
    umber_autopsy_free(&rep);
    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    puts("test_turn_lens_fallback_pixel_parity OK");
}

/* Deterministic mock backend for testing paired medians, floor subtraction, additivity,
 * signed draw deltas, GPU timestamp unavailability, skipped draws, >512 elements, and
 * exact filtered turn semantics (capturing every submitted plan's instance rotation). */
typedef struct mock_backend {
    umber_backend base;
    int width;
    int height;
    bool gpu_timed;
    bool skip_draws;
    bool fail_draw;
    bool fail_finish;
    int deferred_finish_left;
    bool extra_draw_on_single;
    bool paired_script;
    bool frame_cost_by_count;
    bool overflow_on_second_full;
    bool last_is_watch;
    uint32_t full_finish_calls;
    umber_target *watch_target;
    uint32_t script_full_idx;
    uint32_t script_noshadow_idx;
    uint32_t script_nofill_idx;
    const char *clock_script_path;
    const char *clock_script[6];
    uint32_t clock_step;
    bool has_identity;
    umber_device_identity identity;
    const char *unlink_path;
    uint32_t unlink_at_frame;
    void (*midrun_hook)(void *);
    void *midrun_ctx;
    uint32_t midrun_at_frame;
    uint32_t watch_frame_calls;
    bool mutate_on_finish;
    uint32_t mutate_at_finish;
    uint32_t watch_finish_calls;
    umber_device_identity mutated_identity;
    uint64_t override_fill_pixels;
    uint64_t call_idx;
    uint64_t last_gpu_ns;
    uint32_t last_pass_count;
    umber_pass_time last_passes[4];
    float last_fill_cos;
    float last_fill_sin;
    bool saw_fill_turned;
    bool capture_materials;
    uint32_t captured_mat_count;
    umber_gpu_material captured_mats[8];
    bool saw_material_turned;
    bool saw_material_unturned;
    bool saw_material_glass;
    uint64_t mock_material_bytes;
    uint32_t replan_on_cmd_count;
    bool replan_once;
    bool replan_flap;
    uint32_t replan_triggers;
    char error[128];
} mock_backend;

typedef struct mock_target {
    umber_target base;
    int width;
    int height;
} mock_target;

static int mock_image(umber_backend *b, uint32_t slot, int w, int h, const uint8_t *rgba) {
    return 1;
}
static void mock_drop_image(umber_backend *b, uint32_t slot) {}
static umber_target *mock_offscreen(umber_backend *b, int w, int h, int bg, char *why, size_t why_size) {
    mock_target *t = calloc(1, sizeof *t);
    t->base.backend = b;
    t->base.background = bg;
    t->width = w;
    t->height = h;
    return &t->base;
}
static int mock_resize(umber_target *base, int w, int h) {
    mock_target *t = (mock_target *)base;
    t->width = w;
    t->height = h;
    return 1;
}
static void mock_size(const umber_target *base, int *w, int *h) {
    const mock_target *t = (const mock_target *)base;
    *w = t->width;
    *h = t->height;
}
static void mock_capture(umber_target *t) {}
static int mock_captured(const umber_target *t, int *w, int *h) {
    return 0;
}
static int mock_read(umber_target *t, uint8_t *rgba, size_t cap) {
    return 0;
}
static int mock_done(umber_target *t) {
    return 1;
}
static int mock_ready(umber_target *t) {
    return 1;
}
static void mock_close_target(umber_target *t) {
    free(t);
}
static int mock_frame(umber_backend *b, umber_target *t, const umber_plan *plan, umber_record *rec) {
    mock_backend *m = (mock_backend *)b;
    if (m->fail_draw) {
        snprintf(m->error, sizeof m->error, "mock draw failed");
        return 0;
    }
    if (m->skip_draws) {
        return UMBER_FRAME_SKIPPED;
    }
    uint64_t drift = m->call_idx++ * 50u;
    uint64_t gpu = 1000u + drift;
    uint64_t cpu = 500u + drift;
    uint32_t draws = 0;
    if (plan->instance_count > 0) {
        m->saw_fill_turned = false;
        m->saw_material_turned = false;
        m->saw_material_unturned = false;
        m->saw_material_glass = false;
    }
    if (m->capture_materials && plan->instance_count > 0) {
        m->captured_mat_count = plan->has_materials ? (plan->material_count < 8 ? plan->material_count : 8) : 0;
        if (m->captured_mat_count > 0) {
            memcpy(m->captured_mats, plan->materials, m->captured_mat_count * sizeof *m->captured_mats);
        }
    }
    bool has_fill = false, has_shadow = false;
    for (uint32_t i = 0; i < plan->instance_count; i++) {
        uint32_t k = plan->instances[i].meta[0];
        if (k == UMBER_I_FILL) {
            has_fill = true;
            gpu += 3000u;
            cpu += 200u;
            if ((plan->instances[i].meta[3] & UMBER_TURNED) != 0) {
                m->saw_fill_turned = true;
                m->last_fill_cos = plan->instances[i].p2[0];
                m->last_fill_sin = plan->instances[i].p2[1];
            }
        } else if (k == UMBER_I_SHADOW) {
            has_shadow = true;
            gpu += 7000u;
            cpu += 400u;
        } else if (k == UMBER_I_MATERIAL) {
            gpu += 5000u;
            cpu += 300u;
            if ((plan->instances[i].meta[3] & UMBER_TURNED) != 0) {
                m->saw_material_turned = true;
            } else {
                m->saw_material_unturned = true;
            }
            if ((plan->instances[i].meta[3] & UMBER_INST_GLASS) != 0) {
                m->saw_material_glass = true;
            }
        }
    }
    if (m->paired_script && t == m->watch_target) {
        /* 3 rounds (no probe when --no-elements): full=[100,200,300], no-shadow=[90,100,290] -> paired median 10. */
        static const uint64_t FULL_SEQ[3] = {100u, 200u, 300u};
        static const uint64_t NOSHAD_SEQ[3] = {90u, 100u, 290u};
        static const uint64_t NOFILL_SEQ[3] = {80u, 180u, 280u};
        if (has_fill && has_shadow) {
            gpu = FULL_SEQ[(m->script_full_idx++) % 3u];
        } else if (has_fill && !has_shadow) {
            gpu = NOSHAD_SEQ[(m->script_noshadow_idx++) % 3u];
        } else if (!has_fill && has_shadow) {
            gpu = NOFILL_SEQ[(m->script_nofill_idx++) % 3u];
        } else {
            gpu = 50u;
        }
        cpu = gpu;
    } else if (m->clock_script_path != NULL && t == m->watch_target) {
        static const uint64_t FULL_NS[3] = {100u, 200u, 300u};
        static const uint64_t FLOOR_NS[3] = {40u, 40u, 40u};
        uint32_t step = m->clock_step++;
        assert(step < 6u);
        if (plan->instance_count > 0) {
            assert((step & 1u) == 0u);
            gpu = FULL_NS[step / 2u];
        } else {
            assert((step & 1u) == 1u);
            gpu = FLOOR_NS[step / 2u];
        }
        cpu = gpu;
        const char *next_clk = m->clock_script[step];
        if (next_clk != NULL) {
            FILE *fp = fopen(m->clock_script_path, "wb");
            assert(fp != NULL);
            assert(fwrite(next_clk, 1, strlen(next_clk), fp) == strlen(next_clk));
            assert(fclose(fp) == 0);
        }
    } else if (m->frame_cost_by_count && t == m->watch_target) {
        gpu = plan->instance_count == 1 ? 100u : plan->instance_count >= 7 ? 80000u : 50u;
        cpu = gpu;
    }
    if (plan->instance_count > 0) {
        draws = m->extra_draw_on_single && plan->instance_count == 1 ? 2u : 1u;
    }
    rec->draws = draws;
    rec->pipeline_binds = draws;
    rec->descriptor_binds = draws;
    if (m->mock_material_bytes > 0 && plan->has_materials) {
        rec->material_bytes = m->mock_material_bytes;
        rec->bytes_uploaded += m->mock_material_bytes;
    }
    rec->cpu_ns[UMBER_SPAN_INTAKE] = 0;
    rec->cpu_ns[UMBER_SPAN_BATCH] = 0;
    rec->cpu_ns[UMBER_SPAN_RECORD] = cpu;
    m->last_gpu_ns = gpu;
    m->last_is_watch = (t == m->watch_target);
    if (m->last_is_watch) {
        m->watch_frame_calls++;
        if (m->unlink_path != NULL && m->watch_frame_calls == m->unlink_at_frame) {
            assert(unlink(m->unlink_path) == 0);
            m->unlink_path = NULL;
        }
        if (m->midrun_hook != NULL && m->watch_frame_calls == m->midrun_at_frame) {
            void (*fn)(void *) = m->midrun_hook;
            m->midrun_hook = NULL;
            fn(m->midrun_ctx);
        }
    }
    m->last_pass_count = 1;
    snprintf(m->last_passes[0].name, sizeof m->last_passes[0].name, "main");
    m->last_passes[0].element = 0;
    m->last_passes[0].gpu_ns = gpu;
    return UMBER_FRAME_DRAWN;
}
static int mock_apart(umber_backend *b) {
    return 0;
}
static int mock_lost(umber_backend *b) {
    return 0;
}
static int mock_finish(umber_backend *b, umber_record *rec) {
    mock_backend *m = (mock_backend *)b;
    if (m->fail_finish) {
        snprintf(m->error, sizeof m->error, "mock finish failed");
        return 0;
    }
    if (m->deferred_finish_left > 0) {
        m->deferred_finish_left--;
        return 1;
    }
    if (m->override_fill_pixels > 0) {
        if ((rec->recorded & UMBER_RECORD_KINDS) != 0 && rec->kind_instances[UMBER_STAT_FILL] > 0) {
            rec->kind_pixels[UMBER_STAT_FILL] = m->override_fill_pixels;
        }
        if ((rec->recorded & UMBER_RECORD_ELEMENTS) != 0 && rec->element_count > 0) {
            rec->elements[0].pixels = m->override_fill_pixels;
        }
    }
    if (m->overflow_on_second_full && m->last_is_watch && rec->instances > 0 && ++m->full_finish_calls >= 2) {
        rec->flags |= UMBER_RECORD_ELEMENTS_OVERFLOW;
    }
    if (m->gpu_timed) {
        rec->flags |= UMBER_RECORD_GPU_TIMED;
        rec->gpu_ns = m->last_gpu_ns;
        if (rec->recorded & UMBER_RECORD_PASSES) {
            rec->pass_count = m->last_pass_count;
            memcpy(rec->passes, m->last_passes, m->last_pass_count * sizeof *rec->passes);
        }
    }
    if (m->last_is_watch) {
        m->watch_finish_calls++;
        if (m->mutate_on_finish && m->watch_finish_calls == m->mutate_at_finish) {
            m->identity = m->mutated_identity;
            m->mutate_on_finish = false;
        }
    }
    return 1;
}
static int mock_device_identity(umber_backend *b, umber_device_identity *out) {
    mock_backend *m = (mock_backend *)b;
    if (!m->has_identity || m->identity.generation == 0) {
        memset(out, 0, sizeof *out);
        return 0;
    }
    *out = m->identity;
    return 1;
}
static int mock_prepare(umber_backend *b, const umber_plan *plan) {
    return 1;
}
static uint64_t mock_memory(umber_backend *b) {
    return 4096;
}
static const char *mock_error(umber_backend *b) {
    return ((mock_backend *)b)->error;
}
static void mock_destroy(umber_backend *b) {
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
    .prepare = mock_prepare,
    .memory = mock_memory,
    .device_identity = mock_device_identity,
    .error = mock_error,
    .destroy = mock_destroy,
};

static void spy_overlay_cb(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    bool *saw_finished = data;
    if (view->finished != NULL) {
        *saw_finished = true;
    }
}

static void test_deterministic_mock_backend(void) {
    mock_backend *m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &MOCK_OPS;
    m->gpu_timed = true;
    m->extra_draw_on_single = true;
    char why[256] = "";
    umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&m->base, 512, 512, why, sizeof why);
    assert(g != NULL && t != NULL);

    /* 1. Exact paired medians, floor subtraction, additivity, signed negative draws_delta. */
    umber_command cmds[2] = {
        {.kind = UMBER_FILL, .element = 10, .x = 0, .y = 0, .w = 40, .h = 40, .colour = RGBA(255, 0, 0, 255)},
        {.kind = UMBER_SHADOW,
         .element = 20,
         .x = 10,
         .y = 10,
         .w = 50,
         .h = 50,
         .colour = RGBA(0, 0, 0, 200),
         .p = {4.0f}},
    };
    umber_frame fr = {.commands = cmds, .count = 2};
    umber_capture cap = {.width = 512, .height = 512, .frames = &fr, .frame_count = 1};
    umber_autopsy_options opts = {.rounds = 5, .warmup = 1, .seed = 123};
    umber_autopsy_report rep = {0};
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 1);
    assert(rep.gpu_available && rep.gpu_samples == 5);
    assert(fabs(rep.audit.scene_gpu_ns - 10000.0) <= 200.0);
    assert(rep.primitive_count == 2);
    assert(rep.primitives[0].kind == UMBER_SHADOW && fabs(rep.primitives[0].delta_gpu_ns - 7000.0) <= 200.0);
    assert(rep.primitives[1].kind == UMBER_FILL && fabs(rep.primitives[1].delta_gpu_ns - 3000.0) <= 200.0);
    assert(rep.primitives[0].draws_delta == -1 && rep.primitives[1].draws_delta == -1);
    assert(fabs(rep.audit.prim_accounted_gpu - 1.0) < 0.05);
    assert(!rep.audit.noisy);

    /* Signed draws_delta round-trips through JSON cleanly. */
    size_t jlen = umber_autopsy_json(&rep, NULL, 0);
    char *jbuf = malloc(jlen + 1);
    assert(jbuf != NULL && umber_autopsy_json(&rep, jbuf, jlen + 1) == jlen);
    umber_autopsy_report parsed = {0};
    assert(umber_autopsy_parse_json(jbuf, jlen, &parsed, why, sizeof why) == 1);
    assert(parsed.primitives[0].draws_delta == -1 && parsed.elements[0].draws_delta == -1);
    free(jbuf);
    umber_autopsy_free(&parsed);
    umber_autopsy_free(&rep);

    /* 1b. Exact paired median vs difference-of-medians: full=[100,200,300], without-shadow=[90,100,290].
     * Paired diffs [10,100,10] have median 10, strictly different from diff-of-medians (200 - 100 = 100). */
    m->paired_script = true;
    m->watch_target = t;
    m->extra_draw_on_single = false;
    m->script_full_idx = 0;
    m->script_noshadow_idx = 0;
    m->script_nofill_idx = 0;
    umber_autopsy_options popts = {.rounds = 3, .warmup = 0, .warmup_disabled = true, .no_elements = true, .seed = 777};
    assert(umber_autopsy_run(g, t, &cap, &popts, &rep, why, sizeof why) == 1);
    assert(m->script_full_idx == 3 && m->script_noshadow_idx == 3);
    assert(fabs(rep.full.gpu.p50_ns - 200.0) < 1e-6);
    bool saw_paired_shadow = false;
    for (uint32_t i = 0; i < rep.primitive_count; i++) {
        if (rep.primitives[i].kind == UMBER_SHADOW) {
            saw_paired_shadow = true;
            assert(fabs(rep.primitives[i].without_gpu.p50_ns - 100.0) < 1e-6);
            assert(fabs(rep.primitives[i].delta_gpu_ns - 10.0) < 1e-6);
            assert(fabs(rep.primitives[i].delta_cpu_ns - 10.0) < 1e-6);
        }
    }
    assert(saw_paired_shadow);
    umber_autopsy_free(&rep);
    m->paired_script = false;

    /* 1c. Exact 128-bit sequence pixel averaging: 5 frames x 4e18 overflows uint64 sum, exact mean == 4e18. */
    umber_command huge_px_cmd = {
        .kind = UMBER_FILL, .element = 7, .x = 0, .y = 0, .w = 10, .h = 10, .colour = RGBA(255, 255, 255, 255)};
    umber_frame five_fr[5];
    for (int i = 0; i < 5; i++) {
        five_fr[i] = (umber_frame){.commands = &huge_px_cmd, .count = 1};
    }
    umber_capture five_cap = {.width = 512, .height = 512, .frames = five_fr, .frame_count = 5};
    m->override_fill_pixels = UINT64_C(4000000000000000000);
    umber_autopsy_options avg_opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .no_primitives = true, .top_elements = 1};
    assert(umber_autopsy_run(g, t, &five_cap, &avg_opts, &rep, why, sizeof why) == 1);
    assert(rep.full.total_pixels == UINT64_C(4000000000000000000));
    assert(rep.full.kind_pixels[UMBER_STAT_FILL] == UINT64_C(4000000000000000000));
    assert(rep.element_count == 1 && rep.elements[0].pixels == UINT64_C(4000000000000000000));
    umber_autopsy_free(&rep);
    m->override_fill_pixels = 0;

    /* 2. Unavailable GPU timestamps preserve CPU stats and set gpu_available=false. */
    m->gpu_timed = false;
    m->extra_draw_on_single = false;
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 1);
    assert(!rep.gpu_available && rep.gpu_samples == 0);
    assert(rep.full.gpu.p50_ns == 0.0 && rep.audit.scene_gpu_ns == 0.0);
    assert(rep.full.cpu.p50_ns > 0.0 && rep.audit.scene_cpu_ns > 0.0);
    assert(rep.primitives[0].kind == UMBER_SHADOW && rep.primitives[0].delta_cpu_ns > 0.0);
    umber_autopsy_diff_report ndiff = {0};
    assert(umber_autopsy_diff(&rep, &rep, &ndiff, why, sizeof why) == 1);
    assert(!ndiff.gpu_available);
    size_t dlen = umber_autopsy_diff_json(&ndiff, NULL, 0);
    char *dbuf = malloc(dlen + 1);
    assert(dbuf != NULL && umber_autopsy_diff_json(&ndiff, dbuf, dlen + 1) == dlen);
    assert(strstr(dbuf, "\"gpu_available\":false") != NULL);
    assert(strstr(dbuf, "\"full_gpu\":{\"comparable\":false,\"base_ns\":null") != NULL);
    free(dbuf);
    umber_autopsy_diff_free(&ndiff);
    umber_autopsy_free(&rep);

    /* 3. Skipped draw fails cleanly rather than reporting zero-ns frame; core remains safe for finish(NULL). */
    m->gpu_timed = true;
    m->skip_draws = true;
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 0 && strstr(why, "skipped") != NULL);
    assert(umber_finish(g, NULL) == 1);
    m->skip_draws = false;

    /* 4. Exact unfiltered and filtered TURN + LENS fallback semantics verified on submitted plan instances. */
    umber_lens lens = {.deviation = 4.0f, .opacity = 1.0f, .backdrop = 1, .fallbacks = 1};
    umber_command turn_cmds[5] = {
        {.kind = UMBER_TURN, .element = 1, .x = 64, .y = 28, .w = 32, .h = 32, .p = {30.0f}, .ref = 3},
        {.kind = UMBER_LENS, .element = 2, .x = 8, .y = 8, .w = 36, .h = 36, .ref = 0},
        {.kind = UMBER_TURN, .element = 2, .x = 64, .y = 28, .w = 32, .h = 32, .p = {-45.0f}, .ref = 1},
        {.kind = UMBER_FILL, .element = 3, .x = 64, .y = 28, .w = 32, .h = 32, .colour = RGBA(240, 60, 40, 255)},
        {.kind = UMBER_SHADOW,
         .element = 99,
         .x = 0,
         .y = 0,
         .w = 4,
         .h = 4,
         .colour = RGBA(0, 0, 0, 255),
         .p = {2.0f}},
    };
    umber_frame tfr4 = {.commands = turn_cmds, .count = 4, .lenses = &lens, .lens_count = 1};
    umber_capture tcap4 = {.width = 128, .height = 96, .frames = &tfr4, .frame_count = 1};
    umber_frame tfr = {.commands = turn_cmds, .count = 5, .lenses = &lens, .lens_count = 1};
    umber_capture tcap = {.width = 128, .height = 96, .frames = &tfr, .frame_count = 1};
    uint32_t drop99 = 99;
    umber_autopsy_options topts = {
        .rounds = 1,
        .warmup = 0,
        .warmup_disabled = true,
        .no_primitives = true,
        .no_elements = true,
        .glass = UMBER_GLASS_FULL,
    };
    /* Unfiltered 4-command baseline preserves +30 deg in glass mode and -45 deg in fallback mode. */
    assert(umber_autopsy_run(g, t, &tcap4, &topts, &rep, why, sizeof why) == 1);
    assert(m->saw_fill_turned && fabsf(m->last_fill_sin - sinf(30.0f * 3.14159265f / 180.0f)) < 1e-4f);
    umber_autopsy_free(&rep);
    topts.glass = UMBER_GLASS_FALLBACK;
    assert(umber_autopsy_run(g, t, &tcap4, &topts, &rep, why, sizeof why) == 1);
    assert(m->saw_fill_turned && fabsf(m->last_fill_sin - sinf(-45.0f * 3.14159265f / 180.0f)) < 1e-4f);
    umber_autopsy_free(&rep);
    /* Filtered rewrite dropping elem 99 in glass mode must keep +30 deg rotation on FILL. */
    topts.glass = UMBER_GLASS_FULL;
    topts.filter = (umber_autopsy_filter){.without_elements = &drop99, .without_element_count = 1};
    assert(umber_autopsy_run(g, t, &tcap, &topts, &rep, why, sizeof why) == 1);
    assert(m->saw_fill_turned && fabsf(m->last_fill_sin - sinf(30.0f * 3.14159265f / 180.0f)) < 1e-4f);
    umber_autopsy_free(&rep);

    /* Ablating lens in glass mode must NOT resurrect fallback -45 deg turn; FILL keeps +30 deg. */
    topts.filter = (umber_autopsy_filter){.without_kinds = 1u << UMBER_LENS};
    assert(umber_autopsy_run(g, t, &tcap, &topts, &rep, why, sizeof why) == 1);
    assert(m->saw_fill_turned && fabsf(m->last_fill_sin - sinf(30.0f * 3.14159265f / 180.0f)) < 1e-4f);
    umber_autopsy_free(&rep);

    /* Filtered rewrite dropping elem 99 in fallback mode must apply fallback -45 deg turn on FILL. */
    topts.glass = UMBER_GLASS_FALLBACK;
    topts.filter = (umber_autopsy_filter){.without_elements = &drop99, .without_element_count = 1};
    assert(umber_autopsy_run(g, t, &tcap, &topts, &rep, why, sizeof why) == 1);
    assert(m->saw_fill_turned && fabsf(m->last_fill_sin - sinf(-45.0f * 3.14159265f / 180.0f)) < 1e-4f);
    umber_autopsy_free(&rep);

    /* 5. Element overflow accounting:
     * 5a. Exactly 512 tagged elements must not set elements_truncated. */
    umber_command exact512[512];
    for (uint32_t i = 0; i < 512; i++) {
        exact512[i] = (umber_command){.kind = UMBER_FILL,
                                      .element = i + 1,
                                      .x = (float)(i % 50) * 2.0f,
                                      .y = (float)(i / 50) * 2.0f,
                                      .w = 2.0f,
                                      .h = 2.0f,
                                      .colour = RGBA(100, 100, 100, 255)};
    }
    umber_frame fr512 = {.commands = exact512, .count = 512};
    umber_capture cap512 = {.width = 512, .height = 512, .frames = &fr512, .frame_count = 1};
    umber_autopsy_options big_opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .top_elements = 4, .no_primitives = true};
    assert(umber_autopsy_run(g, t, &cap512, &big_opts, &rep, why, sizeof why) == 1);
    assert(!rep.elements_truncated);
    umber_autopsy_free(&rep);

    /* 5b. 512 small fills + 513th culled zero-width 250x250 border must set elements_truncated,
     * must NOT invent 62,500 pixels, and must NOT rank #513 ahead of measured elements. */
    umber_command over513[513];
    memcpy(over513, exact512, sizeof exact512);
    over513[512] = (umber_command){.kind = UMBER_BORDER,
                                   .element = 513,
                                   .x = 0,
                                   .y = 0,
                                   .w = 250.0f,
                                   .h = 250.0f,
                                   .colour = RGBA(255, 0, 0, 255),
                                   .p = {0.0f}};
    umber_frame fr513 = {.commands = over513, .count = 513};
    umber_capture cap513 = {.width = 512, .height = 512, .frames = &fr513, .frame_count = 1};
    assert(umber_autopsy_run(g, t, &cap513, &big_opts, &rep, why, sizeof why) == 1);
    assert(rep.elements_truncated && rep.element_count == 4);
    for (uint32_t i = 0; i < rep.element_count; i++) {
        assert(rep.elements[i].element != 513);
    }
    umber_autopsy_free(&rep);
    umber_autopsy_options all_opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .all_elements = true, .no_primitives = true};
    assert(umber_autopsy_run(g, t, &cap513, &all_opts, &rep, why, sizeof why) == 1);
    bool saw513 = false;
    for (uint32_t i = 0; i < rep.element_count; i++) {
        if (rep.elements[i].element == 513) {
            saw513 = true;
            assert(rep.elements[i].instances == 0 && rep.elements[i].pixels == 0);
        }
    }
    assert(saw513);
    umber_autopsy_free(&rep);

    /* 5c. Two-frame >512-element selection finds heavy measured element #9000 in frame 2. */
    umber_command f0_cmds[520];
    for (uint32_t i = 0; i < 520; i++) {
        f0_cmds[i] = (umber_command){.kind = UMBER_FILL,
                                     .element = i + 1,
                                     .x = (float)(i % 50) * 2.0f,
                                     .y = (float)(i / 50) * 2.0f,
                                     .w = 2.0f,
                                     .h = 2.0f,
                                     .colour = RGBA(100, 100, 100, 255)};
    }
    umber_command f1_cmd = {.kind = UMBER_SHADOW,
                            .element = 9000,
                            .x = 0,
                            .y = 0,
                            .w = 500,
                            .h = 500,
                            .colour = RGBA(0, 0, 0, 255),
                            .p = {2.0f}};
    umber_frame two_fr[2] = {
        {.commands = f0_cmds, .count = 520},
        {.commands = &f1_cmd, .count = 1},
    };
    umber_capture big_cap = {.width = 512, .height = 512, .frames = two_fr, .frame_count = 2};
    assert(umber_autopsy_run(g, t, &big_cap, &big_opts, &rep, why, sizeof why) == 1);
    assert(rep.elements_truncated);
    assert(rep.element_count == 4 && rep.elements[0].element == 9000);
    umber_autopsy_free(&rep);

    /* 5d. Partial element attribution across frames: element #9000 recorded in frame 0 (250x250 = 63,504 px)
     * and overflowed past UMBER_MAX_ELEMENTS in frame 1 must not be published as a half-average (31,752 px). */
    umber_command big_box = {.kind = UMBER_FILL,
                             .element = 9000,
                             .x = 120,
                             .y = 0,
                             .w = 250.0f,
                             .h = 250.0f,
                             .colour = RGBA(20, 200, 40, 255)};
    umber_command ov_frame[513];
    memcpy(ov_frame, exact512, sizeof exact512);
    ov_frame[512] = big_box;
    umber_frame partial_fr[2] = {
        {.commands = &big_box, .count = 1},
        {.commands = ov_frame, .count = 513},
    };
    umber_capture partial_cap = {.width = 512, .height = 512, .frames = partial_fr, .frame_count = 2};
    assert(umber_autopsy_run(g, t, &partial_cap, &big_opts, &rep, why, sizeof why) == 1);
    assert(rep.elements_truncated && rep.element_count == 4);
    for (uint32_t i = 0; i < rep.element_count; i++) {
        assert(rep.elements[i].element != 9000);
    }
    umber_autopsy_free(&rep);
    assert(umber_autopsy_run(g, t, &partial_cap, &all_opts, &rep, why, sizeof why) == 1);
    bool saw_partial_9000 = false;
    for (uint32_t i = 0; i < rep.element_count; i++) {
        if (rep.elements[i].element == 9000) {
            saw_partial_9000 = true;
            assert(rep.elements[i].commands == 0 && rep.elements[i].instances == 0 && rep.elements[i].pixels == 0);
            assert(rep.elements[i].delta_gpu_ns > 0.0);
        }
    }
    assert(saw_partial_9000);
    umber_autopsy_free(&rep);

    /* 5e. Measured top-N excludes incomplete rows even when top_elements exceeds complete_elems. */
    umber_autopsy_options top513_opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .top_elements = 513, .no_primitives = true};
    assert(umber_autopsy_run(g, t, &partial_cap, &top513_opts, &rep, why, sizeof why) == 1);
    assert(rep.elements_truncated && rep.element_count == 512);
    for (uint32_t i = 0; i < rep.element_count; i++) {
        assert(rep.elements[i].element != 9000);
    }
    umber_autopsy_free(&rep);

    /* 5f. --no-elements skips the element probe yet still sets elements_truncated across all rounds. */
    umber_autopsy_options noelem_opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .no_elements = true, .no_primitives = true};
    assert(umber_autopsy_run(g, t, &cap513, &noelem_opts, &rep, why, sizeof why) == 1);
    assert(rep.elements_truncated && rep.element_count == 0);
    umber_autopsy_free(&rep);
    m->overflow_on_second_full = true;
    m->watch_target = t;
    m->full_finish_calls = 0;
    noelem_opts.rounds = 2;
    assert(umber_autopsy_run(g, t, &cap, &noelem_opts, &rep, why, sizeof why) == 1);
    assert(m->full_finish_calls == 2 && rep.elements_truncated && rep.element_count == 0);
    umber_autopsy_free(&rep);
    m->overflow_on_second_full = false;

    /* 5g. Overflowed UMBER_TURN commands mark element #9000 incomplete and set elements_truncated. */
    umber_command turn_ov[515];
    memcpy(turn_ov, exact512, sizeof exact512);
    for (uint32_t i = 0; i < 3; i++) {
        turn_ov[512 + i] = (umber_command){.kind = UMBER_TURN, .element = 9000, .p = {15.0f}, .ref = 0};
    }
    umber_frame turn_ov_fr[2] = {
        {.commands = &big_box, .count = 1},
        {.commands = turn_ov, .count = 515},
    };
    umber_capture turn_ov_cap = {.width = 512, .height = 512, .frames = turn_ov_fr, .frame_count = 2};
    assert(umber_autopsy_run(g, t, &turn_ov_cap, &big_opts, &rep, why, sizeof why) == 1);
    assert(rep.elements_truncated && rep.element_count == 4);
    for (uint32_t i = 0; i < rep.element_count; i++) {
        assert(rep.elements[i].element != 9000);
    }
    umber_autopsy_free(&rep);
    assert(umber_autopsy_run(g, t, &turn_ov_cap, &all_opts, &rep, why, sizeof why) == 1);
    assert(rep.elements_truncated);
    bool saw_turn_9000 = false;
    for (uint32_t i = 0; i < rep.element_count; i++) {
        if (rep.elements[i].element == 9000) {
            saw_turn_9000 = true;
            assert(rep.elements[i].commands == 0 && rep.elements[i].instances == 0 && rep.elements[i].pixels == 0);
        }
    }
    assert(saw_turn_9000);
    umber_autopsy_free(&rep);

    /* 5h. Unrelated overflow with element #9000 appearing only in a glass-skipped fallback keeps #9000 complete. */
    umber_command two_9000[2] = {
        {.kind = UMBER_FILL, .element = 9000, .x = 0, .y = 0, .w = 10.0f, .h = 10.0f, .colour = RGBA(1, 2, 3, 255)},
        {.kind = UMBER_FILL, .element = 9000, .x = 20, .y = 0, .w = 10.0f, .h = 10.0f, .colour = RGBA(1, 2, 3, 255)},
    };
    umber_lens glass_skip_lens = {.deviation = 4.0f, .opacity = 1.0f, .backdrop = 1, .fallbacks = 1};
    umber_command glass_ov[515];
    memcpy(glass_ov, exact512, sizeof exact512);
    glass_ov[512] = (umber_command){
        .kind = UMBER_FILL, .element = 513, .x = 0, .y = 0, .w = 2.0f, .h = 2.0f, .colour = RGBA(9, 9, 9, 255)};
    glass_ov[513] = (umber_command){.kind = UMBER_LENS, .element = 1, .x = 8, .y = 8, .w = 32, .h = 32, .ref = 0};
    glass_ov[514] = (umber_command){
        .kind = UMBER_FILL, .element = 9000, .x = 8, .y = 8, .w = 32.0f, .h = 32.0f, .colour = RGBA(5, 5, 5, 255)};
    umber_frame glass_ov_fr[2] = {
        {.commands = two_9000, .count = 2},
        {.commands = glass_ov, .count = 515, .lenses = &glass_skip_lens, .lens_count = 1},
    };
    umber_capture glass_ov_cap = {.width = 512, .height = 512, .frames = glass_ov_fr, .frame_count = 2};
    assert(umber_autopsy_run(g, t, &glass_ov_cap, &big_opts, &rep, why, sizeof why) == 1);
    assert(rep.elements_truncated);
    bool saw_complete_9000 = false;
    for (uint32_t i = 0; i < rep.element_count; i++) {
        if (rep.elements[i].element == 9000) {
            saw_complete_9000 = true;
            assert(rep.elements[i].commands == 1 && rep.elements[i].instances == 1 && rep.elements[i].pixels == 144);
        }
    }
    assert(saw_complete_9000);
    umber_autopsy_free(&rep);

    /* 5h2. Past UMBER_MAX_LENS_ROWS (128 inactive lenses + 1 glass lens), skipped fallback #9000 stays complete. */
    umber_command eight_9000[8];
    for (uint32_t i = 0; i < 8; i++) {
        eight_9000[i] = (umber_command){.kind = UMBER_FILL,
                                        .element = 9000,
                                        .x = (float)(i * 12),
                                        .y = 0,
                                        .w = 10.0f,
                                        .h = 10.0f,
                                        .colour = RGBA(1, 2, 3, 255)};
    }
    umber_lens lenses65[2] = {
        {.deviation = 4.0f, .opacity = 0.0f, .backdrop = 1, .fallbacks = 0},
        {.deviation = 4.0f, .opacity = 1.0f, .backdrop = 1, .fallbacks = 1},
    };
    umber_command over_lens_rows[512 + 1 + UMBER_MAX_LENS_ROWS + 2];
    memcpy(over_lens_rows, exact512, sizeof exact512);
    over_lens_rows[512] = (umber_command){
        .kind = UMBER_FILL, .element = 513, .x = 0, .y = 0, .w = 2.0f, .h = 2.0f, .colour = RGBA(9, 9, 9, 255)};
    for (uint32_t i = 0; i < UMBER_MAX_LENS_ROWS; i++) {
        over_lens_rows[513 + i] =
            (umber_command){.kind = UMBER_LENS, .element = 1, .x = 8, .y = 8, .w = 16, .h = 16, .ref = 0};
    }
    over_lens_rows[513 + UMBER_MAX_LENS_ROWS] =
        (umber_command){.kind = UMBER_LENS, .element = 1, .x = 8, .y = 8, .w = 32, .h = 32, .ref = 1};
    over_lens_rows[514 + UMBER_MAX_LENS_ROWS] = (umber_command){
        .kind = UMBER_FILL, .element = 9000, .x = 8, .y = 8, .w = 32.0f, .h = 32.0f, .colour = RGBA(5, 5, 5, 255)};
    umber_frame lr_fr[2] = {
        {.commands = eight_9000, .count = 8},
        {.commands = over_lens_rows, .count = 515 + UMBER_MAX_LENS_ROWS, .lenses = lenses65, .lens_count = 2},
    };
    umber_capture lr_cap = {.width = 512, .height = 512, .frames = lr_fr, .frame_count = 2};
    assert(umber_autopsy_run(g, t, &lr_cap, &big_opts, &rep, why, sizeof why) == 1);
    assert(rep.elements_truncated);
    bool saw_65lens_9000 = false;
    for (uint32_t i = 0; i < rep.element_count; i++) {
        if (rep.elements[i].element == 9000) {
            saw_65lens_9000 = true;
            assert(rep.elements[i].commands == 4 && rep.elements[i].instances == 4);
        }
    }
    assert(saw_65lens_9000);
    umber_autopsy_free(&rep);

    /* 5i. Multi-frame per-frame GPU apportionment: expensive frame's small fills outrank cheap frame's large fill. */
    umber_command cheap_big = {
        .kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 200.0f, .h = 200.0f, .colour = RGBA(10, 20, 30, 255)};
    umber_command exp_small[8];
    for (uint32_t i = 0; i < 8; i++) {
        exp_small[i] = (umber_command){.kind = UMBER_FILL,
                                       .element = 10 + i,
                                       .x = (float)(i * 12),
                                       .y = 0,
                                       .w = 10.0f,
                                       .h = 10.0f,
                                       .colour = RGBA(40, 50, 60, 255)};
    }
    umber_frame rank_fr[2] = {
        {.commands = &cheap_big, .count = 1},
        {.commands = exp_small, .count = 8},
    };
    umber_capture rank_cap = {.width = 512, .height = 512, .frames = rank_fr, .frame_count = 2};
    m->frame_cost_by_count = true;
    m->watch_target = t;
    umber_autopsy_options top1_opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .top_elements = 1, .no_primitives = true};
    assert(umber_autopsy_run(g, t, &rank_cap, &top1_opts, &rep, why, sizeof why) == 1);
    assert(rep.element_count == 1 && rep.elements[0].element >= 10 && rep.elements[0].element <= 17);
    umber_autopsy_free(&rep);
    m->frame_cost_by_count = false;

    /* 6. Linear-time turn rewriting handles thousands of overlapping empty turns cleanly. */
    enum { MANY_TURNS = 2000 };
    umber_command *many = calloc(MANY_TURNS + 1, sizeof *many);
    assert(many != NULL);
    for (uint32_t i = 0; i < MANY_TURNS; i++) {
        many[i] = (umber_command){.kind = UMBER_TURN, .element = 1, .p = {10.0f}, .ref = MANY_TURNS - i};
    }
    many[MANY_TURNS] = (umber_command){
        .kind = UMBER_FILL, .element = 2, .x = 0, .y = 0, .w = 8, .h = 8, .colour = RGBA(255, 255, 255, 255)};
    umber_frame many_fr = {.commands = many, .count = MANY_TURNS + 1};
    umber_capture many_cap = {.width = 64, .height = 64, .frames = &many_fr, .frame_count = 1};
    umber_autopsy_options many_opts = {.rounds = 1, .warmup = 0, .warmup_disabled = true, .no_elements = true};
    assert(umber_autopsy_run(g, t, &many_cap, &many_opts, &rep, why, sizeof why) == 1);
    assert(rep.primitive_count == 1 && rep.primitives[0].kind == UMBER_FILL);
    umber_autopsy_free(&rep);
    free(many);

    /* 7. Implicit umber_finish(g, NULL) preserves pending retry and persistent failure, and detaches on forget. */
    umber_record *caller_rec = calloc(1, sizeof *caller_rec);
    assert(caller_rec != NULL);
    umber_recording(g, UMBER_RECORD_PASSES);
    m->gpu_timed = true;
    m->deferred_finish_left = 1;
    assert(umber_draw(g, t, &fr, caller_rec) == 1);
    m->last_gpu_ns = 4000u;
    m->last_passes[0].gpu_ns = 4000u;
    assert(umber_finish(g, NULL) == 1);
    assert((caller_rec->flags & UMBER_RECORD_GPU_TIMED) == 0 && caller_rec->gpu_ns == 0);
    assert(umber_finish(g, NULL) == 1);
    assert((caller_rec->flags & UMBER_RECORD_GPU_TIMED) != 0 && caller_rec->gpu_ns == 4000u &&
           caller_rec->pass_count == 1);
    m->fail_finish = true;
    assert(umber_finish(g, NULL) == 0);
    assert(umber_finish(g, NULL) == 0);
    umber_forget_record(g, caller_rec);
    free(caller_rec);
    assert(umber_finish(g, NULL) == 1);
    m->fail_finish = false;

    /* Confirm umber_finish(g, NULL) is safe after umber_autopsy_run frees its internal record. */
    assert(umber_autopsy_run(g, t, &cap, &avg_opts, &rep, why, sizeof why) == 1);
    umber_autopsy_free(&rep);
    assert(umber_finish(g, NULL) == 1);

    /* 8. Failed or skipped visible draw must not clobber previously published overflow element IDs. */
    umber_command ov7000[513], ov8000[513];
    memcpy(ov7000, exact512, sizeof exact512);
    memcpy(ov8000, exact512, sizeof exact512);
    ov7000[512] = (umber_command){
        .kind = UMBER_FILL, .element = 7000, .x = 0, .y = 0, .w = 4, .h = 4, .colour = RGBA(1, 2, 3, 255)};
    ov8000[512] = (umber_command){
        .kind = UMBER_FILL, .element = 8000, .x = 0, .y = 0, .w = 4, .h = 4, .colour = RGBA(1, 2, 3, 255)};
    umber_frame fr7000 = {.commands = ov7000, .count = 513};
    umber_frame fr8000 = {.commands = ov8000, .count = 513};
    umber_record *rec1 = calloc(1, sizeof *rec1);
    umber_record *rec2 = calloc(1, sizeof *rec2);
    umber_record *rec3 = calloc(1, sizeof *rec3);
    assert(rec1 != NULL && rec2 != NULL && rec3 != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS);
    assert(umber_draw(g, t, &fr7000, rec1) == 1 && umber_finish(g, rec1) == 1);
    const uint32_t *ov_ids = NULL;
    uint32_t ov_n = 0;
    assert(umber_overflow_elements(g, rec1, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
    assert(umber_overflow_elements(g, NULL, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);

    m->fail_draw = true;
    assert(umber_draw(g, t, &fr8000, rec2) == 0);
    m->fail_draw = false;
    assert(umber_overflow_elements(g, rec1, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
    assert(umber_overflow_elements(g, NULL, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
    assert(umber_overflow_elements(g, rec2, &ov_ids, &ov_n) == 0);

    m->skip_draws = true;
    assert(umber_draw(g, t, &fr8000, rec3) == 1);
    m->skip_draws = false;
    assert(umber_overflow_elements(g, rec1, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
    assert(umber_overflow_elements(g, rec3, &ov_ids, &ov_n) == 0);
    assert(umber_overflow_elements(g, NULL, &ov_ids, &ov_n) == 0);
    umber_forget_record(g, rec3);
    free(rec1);
    free(rec2);
    free(rec3);

    /* 8b. Reusing the same record buffer across background or failed visible draws preserves NULL visible lookup. */
    umber_target *bg_mock = umber_background_target(&m->base, 128, 128, why, sizeof why);
    umber_record *reused = calloc(1, sizeof *reused);
    assert(bg_mock != NULL && reused != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS);
    assert(umber_draw(g, t, &fr7000, reused) == 1 && umber_finish(g, reused) == 1);
    assert(umber_overflow_elements(g, NULL, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
    /* Reuse buffer for a background draw overflowing #8000 -> NULL overflow stays #7000, NULL finish errors. */
    assert(umber_draw(g, bg_mock, &fr8000, reused) == 1);
    assert(umber_finish(g, NULL) == 0 && strstr(umber_error(g), "overwritten") != NULL);
    assert(umber_finish(g, reused) == 1);
    assert(umber_overflow_elements(g, reused, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 8000);
    assert(umber_overflow_elements(g, NULL, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
    /* Reuse buffer for a failed visible draw overflowing #8000 -> NULL overflow stays #7000, NULL finish errors. */
    m->fail_draw = true;
    assert(umber_draw(g, t, &fr8000, reused) == 0);
    m->fail_draw = false;
    assert(umber_finish(g, NULL) == 0 && strstr(umber_error(g), "overwritten") != NULL);
    assert(umber_overflow_elements(g, NULL, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
    assert(umber_overflow_elements(g, reused, &ov_ids, &ov_n) == 0);
    umber_forget_record(g, reused);
    free(reused);
    umber_target_close(bg_mock);

    /* 9. umber_prepare must never erase frame 0's published overflow IDs (with or without backend prepare). */
    for (int with_prep = 0; with_prep < 2; with_prep++) {
        umber_backend_ops ops_var = MOCK_OPS;
        if (!with_prep) {
            ops_var.prepare = NULL;
        }
        mock_backend *m0 = calloc(1, sizeof *m0);
        assert(m0 != NULL);
        m0->base.ops = &ops_var;
        m0->gpu_timed = true;
        umber *g0 = umber_open(&m0->base, NULL, 0, why, sizeof why);
        umber_target *t0 = umber_offscreen_target(&m0->base, 128, 128, why, sizeof why);
        umber_record *r0 = calloc(1, sizeof *r0);
        assert(g0 != NULL && t0 != NULL && r0 != NULL);
        umber_recording(g0, UMBER_RECORD_ELEMENTS);
        assert(umber_draw(g0, t0, &fr7000, r0) == 1 && umber_finish(g0, r0) == 1);
        assert(r0->frame == 0);
        assert(umber_overflow_elements(g0, r0, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
        umber_frame empty_prep = {.clear = 0};
        assert(umber_prepare(g0, &empty_prep) == 1);
        assert(umber_overflow_elements(g0, r0, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
        assert(umber_overflow_elements(g0, NULL, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
        umber_forget_record(g0, r0);
        free(r0);
        umber_target_close(t0);
        umber_close(g0);
        umber_backend_close(&m0->base);
    }

    /* 10. Two live cores drawing frame 0 reject cross-core finish/overflow and zero records without mutation. */
    mock_backend *ma = calloc(1, sizeof *ma);
    mock_backend *mb = calloc(1, sizeof *mb);
    assert(ma != NULL && mb != NULL);
    ma->base.ops = &MOCK_OPS;
    mb->base.ops = &MOCK_OPS;
    ma->gpu_timed = true;
    mb->gpu_timed = true;
    umber *ga = umber_open(&ma->base, NULL, 0, why, sizeof why);
    umber *gb = umber_open(&mb->base, NULL, 0, why, sizeof why);
    umber_target *ta = umber_offscreen_target(&ma->base, 128, 128, why, sizeof why);
    umber_target *tb = umber_offscreen_target(&mb->base, 128, 128, why, sizeof why);
    umber_record *ra = calloc(1, sizeof *ra);
    umber_record *rb = calloc(1, sizeof *rb);
    umber_record *rb_snap = calloc(1, sizeof *rb_snap);
    umber_record *zrec = calloc(1, sizeof *zrec);
    umber_record *zrec_snap = calloc(1, sizeof *zrec_snap);
    umber_record *copy_a = calloc(1, sizeof *copy_a);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL && ra != NULL && rb != NULL && rb_snap != NULL &&
           zrec != NULL && zrec_snap != NULL && copy_a != NULL);
    bool overlay_saw_finished = false;
    assert(umber_overlay(ga, spy_overlay_cb, &overlay_saw_finished) == 1);
    umber_recording(ga, UMBER_RECORD_ELEMENTS | UMBER_RECORD_PASSES);
    umber_recording(gb, UMBER_RECORD_ELEMENTS | UMBER_RECORD_PASSES);
    assert(umber_draw(ga, ta, &fr7000, ra) == 1);
    assert(umber_draw(gb, tb, &fr8000, rb) == 1);
    assert(ra->frame == 0 && rb->frame == 0 && ra->core_id != 0 && rb->core_id != 0 && ra->core_id != rb->core_id);
    /* Cross-core and zero-initialized umber_finish/overflow fail at frame 0 without mutating records or overlay. */
    *rb_snap = *rb;
    assert(umber_finish(ga, rb) == 0 && strstr(umber_error(ga), "belong") != NULL);
    assert(memcmp(rb, rb_snap, sizeof *rb) == 0);
    assert(umber_finish(ga, zrec) == 0 && strstr(umber_error(ga), "belong") != NULL);
    assert(memcmp(zrec, zrec_snap, sizeof *zrec) == 0);
    assert(umber_overflow_elements(ga, rb, &ov_ids, &ov_n) == 0 && ov_n == 0 && ov_ids == NULL);
    assert(umber_overflow_elements(gb, ra, &ov_ids, &ov_n) == 0 && ov_n == 0 && ov_ids == NULL);
    assert(umber_overflow_elements(ga, zrec, &ov_ids, &ov_n) == 0);
    *copy_a = *ra;
    assert(umber_overflow_elements(ga, copy_a, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 7000);
    assert(umber_draw(ga, ta, &fr7000, copy_a) == 1);
    assert(!overlay_saw_finished);
    assert(umber_finish(ga, copy_a) == 1 && umber_finish(gb, rb) == 1);
    assert(umber_overlay(ga, NULL, NULL) == 1);
    umber_forget_record(ga, copy_a);
    umber_forget_record(gb, rb);
    free(rb_snap);
    free(zrec);
    free(zrec_snap);
    free(copy_a);
    free(ra);
    free(rb);
    umber_target_close(ta);
    umber_target_close(tb);
    umber_close(ga);
    umber_close(gb);
    umber_backend_close(&ma->base);
    umber_backend_close(&mb->base);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);
    puts("test_deterministic_mock_backend OK");
}

static void test_json_codec_and_diff_presence(void) {
    char why[256] = "";
    umber_autopsy_report base = {
        .width = 640,
        .height = 480,
        .frame_count = 1,
        .rounds = 5,
        .warmup = 2,
        .seed = UINT64_C(0x554d42464155544f),
        .glass = UMBER_GLASS_FULL,
        .gpu_available = true,
        .gpu_samples = 5,
        .profile = "vk13/full",
        .backend = "mock",
    };
    base.full.gpu.p50_ns = 12345.678;
    base.full.cpu.p50_ns = 2345.5;
    base.audit.scene_gpu_ns = 10000.25;
    base.audit.scene_cpu_ns = 2000.125;

    umber_autopsy_primitive p_base[2] = {
        {.kind = UMBER_FILL,
         .instances = 2,
         .pixels = 100,
         .draws_delta = 1,
         .delta_gpu_ns = 3000.5,
         .delta_cpu_ns = 500.25},
        {.kind = UMBER_LENS,
         .instances = 1,
         .pixels = 200,
         .draws_delta = -1,
         .delta_gpu_ns = 7000.0,
         .delta_cpu_ns = 800.0},
    };
    umber_autopsy_element e_base[2] = {
        {.element = 10,
         .name = "caf\xc3\xa9 \xf0\x9f\x98\x80",
         .pixels = 100,
         .delta_gpu_ns = 4000.0,
         .delta_cpu_ns = 300.0},
        {.element = 11, .name = "only-in-base", .pixels = 50, .delta_gpu_ns = 2000.0, .delta_cpu_ns = 150.0},
    };
    base.primitives = p_base;
    base.primitive_count = 2;
    base.elements = e_base;
    base.element_count = 2;

    /* 1. Exact 64-bit seed round-trip (default seed, 2^53+1, UINT64_MAX) and locale independence. */
    const char *old_loc = setlocale(LC_NUMERIC, NULL);
    char saved_loc[64] = "C";
    if (old_loc != NULL) {
        snprintf(saved_loc, sizeof saved_loc, "%s", old_loc);
    }
    const char *comma_locales[] = {"de_DE.UTF-8", "fr_FR.UTF-8", "pt_BR.UTF-8", "es_ES.UTF-8"};
    for (size_t i = 0; i < sizeof comma_locales / sizeof *comma_locales; i++) {
        if (setlocale(LC_NUMERIC, comma_locales[i]) != NULL) {
            break;
        }
    }
    uint64_t seeds[3] = {UINT64_C(0x554d42464155544f), UINT64_C(9007199254740993), UINT64_MAX};
    for (int i = 0; i < 3; i++) {
        base.seed = seeds[i];
        size_t len = umber_autopsy_json(&base, NULL, 0);
        char *buf = malloc(len + 1);
        assert(buf != NULL && umber_autopsy_json(&base, buf, len + 1) == len);
        assert(strstr(buf, "12345.678") != NULL);
        umber_autopsy_report got = {0};
        assert(umber_autopsy_parse_json(buf, len, &got, why, sizeof why) == 1);
        assert(got.seed == seeds[i]);
        assert(fabs(got.full.gpu.p50_ns - 12345.678) < 1e-3);
        assert(strcmp(got.elements[0].name, "caf\xc3\xa9 \xf0\x9f\x98\x80") == 0);
        umber_autopsy_free(&got);
        free(buf);
    }
    setlocale(LC_NUMERIC, saved_loc);

    /* 2. Build valid JSON to mutate for negative codec tests. */
    base.seed = UINT64_C(0x554d42464155544f);
    size_t vlen = umber_autopsy_json(&base, NULL, 0);
    char *vjson = malloc(vlen + 1);
    assert(vjson != NULL && umber_autopsy_json(&base, vjson, vlen + 1) == vlen);

    umber_autopsy_report bad = {0};
    /* 2a. Emits umber-autopsy/2; incomplete format-only object rejected. */
    assert(strstr(vjson, "\"format\":\"umber-autopsy/2\"") != NULL);
    const char *incomplete = "{\"format\":\"umber-autopsy/2\"}";
    assert(umber_autopsy_parse_json(incomplete, strlen(incomplete), &bad, why, sizeof why) == 0);

    /* 2a-legacy. Legacy umber-autopsy/1 parses both original 15-field and extended 18-field forms,
     * while rejecting partial subsets of availability metadata. */
    const char *gpu_avail_pos = strstr(vjson, "\"gpu_available\":true,");
    const char *prof_after_v2 = strstr(vjson, "\"profile\":\"vk13/full\"");
    assert(gpu_avail_pos != NULL && prof_after_v2 != NULL && prof_after_v2 > gpu_avail_pos);
    char *v1_json = malloc(vlen + 1);
    assert(v1_json != NULL);
    size_t pre_v2 = (size_t)(gpu_avail_pos - vjson);
    memcpy(v1_json, vjson, pre_v2);
    memcpy(v1_json + pre_v2, prof_after_v2, vlen - (size_t)(prof_after_v2 - vjson) + 1);
    char *fmt_slot = strstr(v1_json, "umber-autopsy/2");
    assert(fmt_slot != NULL);
    fmt_slot[strlen("umber-autopsy/")] = '1';
    umber_autopsy_report leg = {0};
    assert(umber_autopsy_parse_json(v1_json, strlen(v1_json), &leg, why, sizeof why) == 1);
    assert(!leg.gpu_available && leg.gpu_samples == 0 && !leg.elements_truncated);
    assert(fabs(leg.full.gpu.p50_ns - 12345.678) < 1e-3 && leg.primitive_count == 2 && leg.element_count == 2);
    umber_autopsy_free(&leg);
    free(v1_json);

    /* Extended 18-field umber-autopsy/1 preserves explicit availability fields. */
    char *v1_ext = malloc(vlen + 1);
    assert(v1_ext != NULL);
    memcpy(v1_ext, vjson, vlen + 1);
    strstr(v1_ext, "umber-autopsy/2")[strlen("umber-autopsy/")] = '1';
    assert(umber_autopsy_parse_json(v1_ext, vlen, &leg, why, sizeof why) == 1);
    assert(leg.gpu_available && leg.gpu_samples == 5 && !leg.elements_truncated);
    umber_autopsy_free(&leg);

    /* Partial umber-autopsy/1 (missing gpu_samples/elements_truncated while keeping gpu_available) is rejected. */
    const char *gs_pos = strstr(v1_ext, "\"gpu_samples\":5,");
    const char *pf_pos = strstr(v1_ext, "\"profile\":\"vk13/full\"");
    assert(gs_pos != NULL && pf_pos != NULL && pf_pos > gs_pos);
    char *v1_partial = malloc(vlen + 1);
    assert(v1_partial != NULL);
    size_t pre_gs = (size_t)(gs_pos - v1_ext);
    memcpy(v1_partial, v1_ext, pre_gs);
    memcpy(v1_partial + pre_gs, pf_pos, strlen(pf_pos) + 1);
    assert(umber_autopsy_parse_json(v1_partial, strlen(v1_partial), &bad, why, sizeof why) == 0);
    free(v1_partial);
    free(v1_ext);

    /* 2a-syntax. Strict signed integer rejects whitespace after '-' and elements array rejects duplicate IDs. */
    const char *neg_draw = strstr(vjson, "\"draws_delta\":-1");
    assert(neg_draw != NULL);
    size_t nd_off = (size_t)(neg_draw - vjson);
    char *bad_neg = malloc(vlen + 4);
    assert(bad_neg != NULL);
    memcpy(bad_neg, vjson, nd_off);
    memcpy(bad_neg + nd_off, "\"draws_delta\":- 1", 17);
    memcpy(bad_neg + nd_off + 17, neg_draw + 16, vlen - nd_off - 16 + 1);
    assert(umber_autopsy_parse_json(bad_neg, strlen(bad_neg), &bad, why, sizeof why) == 0);
    free(bad_neg);

    const char *elem11 = strstr(vjson, "{\"element\":11,");
    assert(elem11 != NULL);
    size_t e11_off = (size_t)(elem11 - vjson);
    char *dup_eid = malloc(vlen + 1);
    assert(dup_eid != NULL);
    memcpy(dup_eid, vjson, vlen + 1);
    dup_eid[e11_off + 12] = '0'; /* change 11 -> 10 to duplicate element 10 */
    assert(umber_autopsy_parse_json(dup_eid, vlen, &bad, why, sizeof why) == 0);
    free(dup_eid);

    /* 2a-utf8-emit. Serializer sanitizes any stray invalid UTF-8 byte so emitted JSON always parses cleanly. */
    umber_autopsy_report bad_prof = base;
    snprintf(bad_prof.profile, sizeof bad_prof.profile, "bad\xffprof");
    size_t slen = umber_autopsy_json(&bad_prof, NULL, 0);
    char *sbuf = malloc(slen + 1);
    assert(sbuf != NULL && umber_autopsy_json(&bad_prof, sbuf, slen + 1) == slen);
    assert(umber_autopsy_parse_json(sbuf, slen, &leg, why, sizeof why) == 1);
    assert(valid_utf8(leg.profile));
    umber_autopsy_free(&leg);
    free(sbuf);

    /* 2b. Duplicate primitives array must be rejected. */
    const char *p_pos = strstr(vjson, "\"primitives\":[");
    const char *e_pos = strstr(vjson, ",\"elements\":[");
    assert(p_pos != NULL && e_pos != NULL);
    size_t prim_sec_len = (size_t)(e_pos - p_pos);
    char *dup_prim = malloc(vlen + prim_sec_len + 4);
    assert(dup_prim != NULL);
    size_t head = (size_t)(e_pos - vjson);
    memcpy(dup_prim, vjson, head);
    dup_prim[head] = ',';
    memcpy(dup_prim + head + 1, p_pos, prim_sec_len);
    memcpy(dup_prim + head + 1 + prim_sec_len, e_pos, vlen - head + 1);
    assert(umber_autopsy_parse_json(dup_prim, strlen(dup_prim), &bad, why, sizeof why) == 0);
    free(dup_prim);

    /* 2c. Duplicate elements array must be rejected. */
    const char *a_pos = strstr(vjson, ",\"audit\":{");
    assert(a_pos != NULL);
    size_t elem_sec_len = (size_t)(a_pos - (e_pos + 1));
    char *dup_elem = malloc(vlen + elem_sec_len + 4);
    assert(dup_elem != NULL);
    size_t ehead = (size_t)(a_pos - vjson);
    memcpy(dup_elem, vjson, ehead);
    dup_elem[ehead] = ',';
    memcpy(dup_elem + ehead + 1, e_pos + 1, elem_sec_len);
    memcpy(dup_elem + ehead + 1 + elem_sec_len, a_pos, vlen - ehead + 1);
    assert(umber_autopsy_parse_json(dup_elem, strlen(dup_elem), &bad, why, sizeof why) == 0);
    free(dup_elem);

    /* 2d. RFC 8259 \uXXXX + surrogate pairs accepted; invalid escapes, surrogates, NUL, invalid UTF-8 rejected. */
    const char *prof_key = strstr(vjson, "\"profile\":\"vk13/full\"");
    assert(prof_key != NULL);
    size_t p_off = (size_t)(prof_key - vjson);
    const char *esc_cases[] = {
        "\"profile\":\"caf\\u00e9 \\uD83D\\uDE00\"", "\"profile\":\"bad\\qescape\"", "\"profile\":\"lone\\uD800surr\"",
        "\"profile\":\"lone\\uDC00surr\"",           "\"profile\":\"ctrl\x01char\"", "\"profile\":\"nul\\u0000cut\"",
        "\"pro\\u0000file\":\"vk13/full\"",          "\"profile\":\"bad\xffutf8\"",  "\"profile\":\"over\xc0\xaflog\"",
        "\"profile\":\"surr\xed\xa0\x80utf8\"",
    };
    for (int i = 0; i < 10; i++) {
        char *mut = malloc(vlen + 128);
        assert(mut != NULL);
        memcpy(mut, vjson, p_off);
        size_t rep_len = strlen(esc_cases[i]);
        memcpy(mut + p_off, esc_cases[i], rep_len);
        memcpy(mut + p_off + rep_len, vjson + p_off + strlen("\"profile\":\"vk13/full\""),
               vlen - p_off - strlen("\"profile\":\"vk13/full\"") + 1);
        int ok = umber_autopsy_parse_json(mut, strlen(mut), &bad, why, sizeof why);
        if (i == 0) {
            assert(ok == 1 && strcmp(bad.profile, "caf\xc3\xa9 \xf0\x9f\x98\x80") == 0);
            umber_autopsy_free(&bad);
        } else {
            assert(ok == 0);
        }
        free(mut);
    }

    /* 2d-maps. Missing keys in passes, cpu_spans, kinds, and pass_delta_gpu_ns must be rejected. */
    const char *empty_passes_s = strstr(vjson, "\"passes\":{");
    const char *counts_after_p = strstr(vjson, ",\"counts\":{");
    assert(empty_passes_s != NULL && counts_after_p != NULL);
    char *miss_pass = malloc(vlen + 32);
    assert(miss_pass != NULL);
    size_t mp_off = (size_t)(empty_passes_s - vjson);
    memcpy(miss_pass, vjson, mp_off);
    memcpy(miss_pass + mp_off, "\"passes\":{}", 11);
    memcpy(miss_pass + mp_off + 11, counts_after_p, vlen - (size_t)(counts_after_p - vjson) + 1);
    assert(umber_autopsy_parse_json(miss_pass, strlen(miss_pass), &bad, why, sizeof why) == 0);
    free(miss_pass);

    const char *map_drops[] = {
        ",\"wait\":{\"p50_ns\":0.000,\"p95_ns\":0.000,\"p99_ns\":0.000,\"min_ns\":0.000,\"max_ns\":0.000,\"iqr_ns\":0."
        "000,\"mad_ns\":0.000}",
        ",\"punch\":{\"instances\":0,\"pixels\":0}",
        ",\"other\":0.000",
    };
    for (int i = 0; i < 3; i++) {
        const char *hit = strstr(vjson, map_drops[i]);
        assert(hit != NULL);
        size_t h_off = (size_t)(hit - vjson);
        size_t h_len = strlen(map_drops[i]);
        char *mut = malloc(vlen + 1);
        assert(mut != NULL);
        memcpy(mut, vjson, h_off);
        memcpy(mut + h_off, hit + h_len, vlen - h_off - h_len + 1);
        assert(umber_autopsy_parse_json(mut, strlen(mut), &bad, why, sizeof why) == 0);
        free(mut);
    }

    /* 2e. Multibyte UTF-8 truncation at 63-byte profile boundary keeps valid UTF-8. */
    char long_prof[96];
    memset(long_prof, 'a', 61);
    memcpy(long_prof + 61, "\xf0\x9f\x98\x80", 4);
    long_prof[65] = '\0';
    char *mut_long = malloc(vlen + 128);
    assert(mut_long != NULL);
    memcpy(mut_long, vjson, p_off);
    int wn = snprintf(mut_long + p_off, 128, "\"profile\":\"%s\"", long_prof);
    memcpy(mut_long + p_off + (size_t)wn, vjson + p_off + strlen("\"profile\":\"vk13/full\""),
           vlen - p_off - strlen("\"profile\":\"vk13/full\"") + 1);
    assert(umber_autopsy_parse_json(mut_long, strlen(mut_long), &bad, why, sizeof why) == 1);
    assert(valid_utf8(bad.profile) && strlen(bad.profile) == 61);
    umber_autopsy_free(&bad);
    free(mut_long);

    /* 2f. Non-integer and overflowing uint64 seed rejected. */
    const char *seed_key = strstr(vjson, "\"seed\":6146641935941850191");
    assert(seed_key != NULL);
    size_t s_off = (size_t)(seed_key - vjson);
    const char *bad_seeds[] = {"\"seed\":1.5", "\"seed\":-1", "\"seed\":18446744073709551616"};
    for (int i = 0; i < 3; i++) {
        char *mut = malloc(vlen + 64);
        assert(mut != NULL);
        memcpy(mut, vjson, s_off);
        size_t rl = strlen(bad_seeds[i]);
        memcpy(mut + s_off, bad_seeds[i], rl);
        memcpy(mut + s_off + rl, vjson + s_off + strlen("\"seed\":6146641935941850191"),
               vlen - s_off - strlen("\"seed\":6146641935941850191") + 1);
        assert(umber_autopsy_parse_json(mut, strlen(mut), &bad, why, sizeof why) == 0);
        free(mut);
    }

    /* 2g. Consistency between gpu_available, gpu_samples, and rounds. */
    const char *ga_key = strstr(vjson, "\"gpu_available\":true,\"gpu_samples\":5");
    assert(ga_key != NULL);
    size_t ga_off = (size_t)(ga_key - vjson);
    size_t ga_len = strlen("\"gpu_available\":true,\"gpu_samples\":5");
    const char *gpu_meta_cases[] = {
        "\"gpu_available\":false,\"gpu_samples\":3", "\"gpu_available\":true,\"gpu_samples\":0",
        "\"gpu_available\":true,\"gpu_samples\":4",  "\"gpu_available\":true,\"gpu_samples\":6",
        "\"gpu_available\":false,\"gpu_samples\":6",
    };
    for (int i = 0; i < 5; i++) {
        char *mut = malloc(vlen + 64);
        assert(mut != NULL);
        memcpy(mut, vjson, ga_off);
        size_t rl = strlen(gpu_meta_cases[i]);
        memcpy(mut + ga_off, gpu_meta_cases[i], rl);
        memcpy(mut + ga_off + rl, vjson + ga_off + ga_len, vlen - ga_off - ga_len + 1);
        int ok = umber_autopsy_parse_json(mut, strlen(mut), &bad, why, sizeof why);
        if (i == 0) {
            assert(ok == 1 && !bad.gpu_available && bad.gpu_samples == 3);
            umber_autopsy_free(&bad);
        } else {
            assert(ok == 0);
        }
        free(mut);
    }

    /* 2h. Duplicate decoded keys rejected for unknown top-level members and nested skipped objects. */
    const char *extra_cases[] = {
        ",\"extra\":{\"k\":1,\"m\":2}}",
        ",\"extra\":1,\"extra\":2}",
        ",\"extra\":1,\"extr\\u0061\":2}",
        ",\"extra\":{\"k\":1,\"k\":2}}",
        ",\"extra\":{\"k\":1,\"nested\":[{\"a\":1,\"a\":2}]}}",
    };
    for (int i = 0; i < 5; i++) {
        size_t rl = strlen(extra_cases[i]);
        char *mut = malloc(vlen + rl + 1);
        assert(mut != NULL);
        memcpy(mut, vjson, vlen - 1);
        memcpy(mut + vlen - 1, extra_cases[i], rl + 1);
        int ok = umber_autopsy_parse_json(mut, vlen - 1 + rl, &bad, why, sizeof why);
        if (i == 0) {
            assert(ok == 1);
            umber_autopsy_free(&bad);
        } else {
            assert(ok == 0);
        }
        free(mut);
    }

    /* 2i. Many distinct unknown keys trigger hash-table rehash cleanly, and late duplicates are rejected. */
    size_t many_cap = vlen + 256 * 20 + 64;
    char *many_ok = malloc(many_cap);
    assert(many_ok != NULL);
    memcpy(many_ok, vjson, vlen - 1);
    size_t mpos = vlen - 1;
    for (int i = 0; i < 256; i++) {
        mpos += (size_t)snprintf(many_ok + mpos, many_cap - mpos, ",\"u%d\":%d", i, i);
    }
    many_ok[mpos++] = '}';
    many_ok[mpos] = '\0';
    assert(umber_autopsy_parse_json(many_ok, mpos, &bad, why, sizeof why) == 1);
    umber_autopsy_free(&bad);
    mpos--;
    mpos += (size_t)snprintf(many_ok + mpos, many_cap - mpos, ",\"u128\":0}");
    assert(umber_autopsy_parse_json(many_ok, mpos, &bad, why, sizeof why) == 0);
    free(many_ok);
    free(vjson);

    /* 3. Diff presence tracking: base-only and candidate-only rows do not fabricate deltas. */
    umber_autopsy_report cand = base;
    umber_autopsy_primitive p_cand[2] = {
        {.kind = UMBER_FILL, .instances = 2, .pixels = 100, .delta_gpu_ns = 3500.5, .delta_cpu_ns = 600.25},
        {.kind = UMBER_SHADOW, .instances = 1, .pixels = 150, .delta_gpu_ns = 5000.0, .delta_cpu_ns = 400.0},
    };
    umber_autopsy_element e_cand[2] = {
        {.element = 10, .name = "shared", .pixels = 100, .delta_gpu_ns = 4500.0, .delta_cpu_ns = 350.0},
        {.element = 12, .name = "only-in-cand", .pixels = 80, .delta_gpu_ns = 1800.0, .delta_cpu_ns = 120.0},
    };
    cand.primitives = p_cand;
    cand.primitive_count = 2;
    cand.elements = e_cand;
    cand.element_count = 2;

    umber_autopsy_diff_report diff = {0};
    assert(umber_autopsy_diff(&base, &cand, &diff, why, sizeof why) == 1);
    assert(diff.gpu_available && diff.primitive_count == 3 && diff.element_count == 3);
    /* Comparable row sorts first. */
    assert(diff.elements[0].element == 10 && diff.elements[0].in_base && diff.elements[0].in_candidate);
    assert(fabs(diff.elements[0].gpu.delta_ns - 500.0) < 1e-6);
    bool saw11 = false, saw12 = false;
    for (uint32_t i = 1; i < diff.element_count; i++) {
        if (diff.elements[i].element == 11) {
            saw11 = true;
            assert(diff.elements[i].in_base && !diff.elements[i].in_candidate && diff.elements[i].gpu.delta_ns == 0.0);
        } else if (diff.elements[i].element == 12) {
            saw12 = true;
            assert(!diff.elements[i].in_base && diff.elements[i].in_candidate && diff.elements[i].gpu.delta_ns == 0.0);
        }
    }
    assert(saw11 && saw12);
    size_t dlen = umber_autopsy_diff_json(&diff, NULL, 0);
    char *dbuf = malloc(dlen + 1);
    assert(dbuf != NULL && umber_autopsy_diff_json(&diff, dbuf, dlen + 1) == dlen);
    assert(strstr(dbuf, "\"format\":\"umber-autopsy-diff/2\"") != NULL);
    assert(strstr(dbuf, "\"in_base\":true,\"in_candidate\":false,\"comparable\":false") != NULL);
    assert(strstr(dbuf, "\"in_base\":false,\"in_candidate\":true,\"comparable\":false") != NULL);
    assert(strstr(dbuf, "\"delta_ns\":null") != NULL);
    free(dbuf);
    umber_autopsy_diff_free(&diff);

    /* 4. Mixed GPU-availability diff preserves the measured side and nulls only the missing side + delta. */
    umber_autopsy_report gpu_side = base;
    gpu_side.full.gpu.p50_ns = 100.0;
    gpu_side.full.passes[UMBER_AUTOPSY_PASS_MAIN].p50_ns = 80.0;
    umber_autopsy_report nogpu_side = cand;
    nogpu_side.gpu_available = false;
    nogpu_side.gpu_samples = 0;
    nogpu_side.full.gpu.p50_ns = 0.0;
    umber_autopsy_diff_report mdiff = {0};
    assert(umber_autopsy_diff(&gpu_side, &nogpu_side, &mdiff, why, sizeof why) == 1);
    assert(mdiff.base_gpu_available && !mdiff.candidate_gpu_available && !mdiff.gpu_available);
    assert(fabs(mdiff.full_gpu.base_ns - 100.0) < 1e-6);
    assert(fabs(mdiff.passes[UMBER_AUTOPSY_PASS_MAIN].base_ns - 80.0) < 1e-6);
    size_t mlen = umber_autopsy_diff_json(&mdiff, NULL, 0);
    char *mbuf = malloc(mlen + 1);
    assert(mbuf != NULL && umber_autopsy_diff_json(&mdiff, mbuf, mlen + 1) == mlen);
    assert(strstr(mbuf, "\"gpu_available\":false,\"base_gpu_available\":true,\"candidate_gpu_available\":false") !=
           NULL);
    assert(strstr(mbuf, "\"full_gpu\":{\"comparable\":false,\"base_ns\":100.000,\"candidate_ns\":null,"
                        "\"delta_ns\":null,\"delta_us\":null,\"delta_pct\":null}") != NULL);
    free(mbuf);
    umber_autopsy_diff_free(&mdiff);

    /* 5. Zero, tiny, huge, and non-finite ratio baseline percentages behave accurately without overflow. */
    umber_autopsy_report zbase = base;
    zbase.full.gpu.p50_ns = 0.0;
    zbase.floor.gpu.p50_ns = 1e-9;
    zbase.audit.scene_gpu_ns = 1e307;
    zbase.full.cpu.p50_ns = 1e-308;
    umber_autopsy_report zcand = cand;
    zcand.full.gpu.p50_ns = 1000.0;
    zcand.floor.gpu.p50_ns = 2e-9;
    zcand.audit.scene_gpu_ns = 2e307;
    zcand.full.cpu.p50_ns = 1e308;
    umber_autopsy_diff_report zdiff = {0};
    assert(umber_autopsy_diff(&zbase, &zcand, &zdiff, why, sizeof why) == 1);
    assert(fabs(zdiff.full_gpu.delta_ns - 1000.0) < 1e-6 && !zdiff.full_gpu.has_pct);
    assert(zdiff.floor_gpu.has_pct && fabs(zdiff.floor_gpu.delta_pct - 100.0) < 1e-6);
    assert(zdiff.scene_gpu.has_pct && isfinite(zdiff.scene_gpu.delta_pct) &&
           fabs(zdiff.scene_gpu.delta_pct - 100.0) < 1e-6);
    assert(!zdiff.full_cpu.has_pct);
    size_t zlen = umber_autopsy_diff_json(&zdiff, NULL, 0);
    char *zbuf = malloc(zlen + 1);
    assert(zbuf != NULL && umber_autopsy_diff_json(&zdiff, zbuf, zlen + 1) == zlen);
    assert(strstr(zbuf, "\"full_gpu\":{\"comparable\":true,\"base_ns\":0.000,\"candidate_ns\":1000.000,"
                        "\"delta_ns\":1000.000,\"delta_us\":1.000,\"delta_pct\":null}") != NULL);
    assert(strstr(zbuf, "\"floor_gpu\":{\"comparable\":true,\"base_ns\":0.000,\"candidate_ns\":0.000,"
                        "\"delta_ns\":0.000,\"delta_us\":0.000,\"delta_pct\":100.000}") != NULL);
    assert(strstr(zbuf, "\"delta_pct\":100.000") != NULL);
    free(zbuf);
    umber_autopsy_diff_free(&zdiff);

    puts("test_json_codec_and_diff_presence OK");
}

static char *strip_all_json_kind_entries(const char *src, const char *kind_key) {
    char pat[64];
    snprintf(pat, sizeof pat, ",\"%s\":{", kind_key);
    size_t pat_len = strlen(pat);
    size_t len = strlen(src);
    char *out = malloc(len + 1);
    assert(out != NULL);
    const char *p = src;
    char *w = out;
    int removed = 0;
    while (*p != '\0') {
        if (strncmp(p, pat, pat_len) == 0) {
            const char *q = strchr(p + pat_len, '}');
            assert(q != NULL);
            p = q + 1;
            removed++;
            continue;
        }
        *w++ = *p++;
    }
    *w = '\0';
    assert(removed > 0);
    return out;
}

static void test_pre_l2_nine_kind_json_compat(void) {
    char why[256] = "";
    umber_autopsy_report rep = {
        .width = 240,
        .height = 160,
        .frame_count = 1,
        .rounds = 2,
        .warmup = 0,
        .seed = UINT64_C(0x554d42464155544f),
        .glass = UMBER_GLASS_FULL,
        .gpu_available = true,
        .gpu_samples = 2,
        .profile = "vk13/full",
        .backend = "mock",
    };
    rep.full.gpu.p50_ns = 10000.0;
    rep.full.cpu.p50_ns = 2000.0;
    rep.full.viewport_pixels_available = true;
    rep.full.viewport_total_pixels = 500;
    rep.full.kind_instances[UMBER_STAT_FILL] = 2;
    rep.full.kind_pixels[UMBER_STAT_FILL] = 600;
    rep.full.viewport_kind_pixels[UMBER_STAT_FILL] = 500;
    rep.floor.viewport_pixels_available = true;

    /* 1. 9-kind umber-autopsy/2 report (no "material") with viewport pixels parses & diffs cleanly. */
    size_t jlen = umber_autopsy_json(&rep, NULL, 0);
    char *full_json = malloc(jlen + 1);
    assert(full_json != NULL && umber_autopsy_json(&rep, full_json, jlen + 1) == jlen);
    char *nine_kind = strip_all_json_kind_entries(full_json, "material");
    umber_autopsy_report parsed = {0};
    assert(umber_autopsy_parse_json(nine_kind, strlen(nine_kind), &parsed, why, sizeof why) == 1);
    assert(parsed.full.viewport_pixels_available && parsed.floor.viewport_pixels_available);
    assert(parsed.full.kind_instances[UMBER_STAT_MATERIAL] == 0 && parsed.full.kind_pixels[UMBER_STAT_MATERIAL] == 0 &&
           parsed.full.viewport_kind_pixels[UMBER_STAT_MATERIAL] == 0);
    assert(parsed.floor.kind_instances[UMBER_STAT_MATERIAL] == 0 &&
           parsed.floor.viewport_kind_pixels[UMBER_STAT_MATERIAL] == 0);
    umber_autopsy_diff_report diff = {0};
    assert(umber_autopsy_diff(&parsed, &parsed, &diff, why, sizeof why) == 1);
    umber_autopsy_diff_free(&diff);
    assert(umber_autopsy_diff(&parsed, &rep, &diff, why, sizeof why) == 1);
    umber_autopsy_diff_free(&diff);
    umber_autopsy_free(&parsed);
    free(nine_kind);

    /* 2. Missing a legacy kind (e.g., "punch") is still strictly rejected. */
    char *missing_punch = strip_all_json_kind_entries(full_json, "punch");
    assert(umber_autopsy_parse_json(missing_punch, strlen(missing_punch), &parsed, why, sizeof why) == 0);
    free(missing_punch);

    /* 3. Present "material" entry with null viewport_pixels when viewport_pixels_available is true is rejected. */
    const char *needle = "\"material\":{\"instances\":0,\"pixels\":0,\"viewport_pixels\":0}";
    const char *hit = strstr(full_json, needle);
    assert(hit != NULL);
    const char *repl = "\"material\":{\"instances\":0,\"pixels\":0,\"viewport_pixels\":null}";
    size_t bad_cap = strlen(full_json) + strlen(repl) + 1;
    char *bad_vp = malloc(bad_cap);
    assert(bad_vp != NULL);
    size_t pre = (size_t)(hit - full_json);
    memcpy(bad_vp, full_json, pre);
    memcpy(bad_vp + pre, repl, strlen(repl));
    strcpy(bad_vp + pre + strlen(repl), hit + strlen(needle));
    assert(umber_autopsy_parse_json(bad_vp, strlen(bad_vp), &parsed, why, sizeof why) == 0);
    free(bad_vp);
    free(full_json);

    /* 4. 9-kind umber-autopsy/2 report without viewport pixels parses cleanly too. */
    rep.full.viewport_pixels_available = false;
    rep.floor.viewport_pixels_available = false;
    jlen = umber_autopsy_json(&rep, NULL, 0);
    full_json = malloc(jlen + 1);
    assert(full_json != NULL && umber_autopsy_json(&rep, full_json, jlen + 1) == jlen);
    nine_kind = strip_all_json_kind_entries(full_json, "material");
    assert(umber_autopsy_parse_json(nine_kind, strlen(nine_kind), &parsed, why, sizeof why) == 1);
    assert(!parsed.full.viewport_pixels_available && !parsed.floor.viewport_pixels_available);
    assert(parsed.full.kind_instances[UMBER_STAT_MATERIAL] == 0);
    umber_autopsy_free(&parsed);
    free(nine_kind);
    free(full_json);
    puts("test_pre_l2_nine_kind_json_compat OK");
}

static void test_autopsy_ablation_json_and_diff(const char *font_path) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .validation = true,
        .cpu = true,
        .cpu_lenses = true,
    };
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 320, 240, why, sizeof why);
    assert(g != NULL && t != NULL);

    uint8_t img[16 * 16 * 4];
    fill_img(img, 16, 16, 100, 180, 240);
    umber_capture_image ci = {.ref = 1, .width = 16, .height = 16, .rgba = img};
    umber_capture_name names[] = {
        {1, "backdrop"},
        {2, "turned-box"},
        {3, "heavy-glass"},
        {4, "headline"},
    };
    umber_lens lens = {
        .deviation = 14.0f,
        .reach = 10.0f,
        .band = 18.0f,
        .scatter = 2.0f,
        .vivid = 0.2f,
        .opacity = 1.0f,
        .tint = {0.95f, 0.96f, 1.0f, 0.25f},
        .backdrop = 5,
        .fallbacks = 1,
    };
    const char *label = "Ablation Probe 12345";
    umber_command cmds[] = {
        {.kind = UMBER_GRADIENT,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = 320,
         .h = 240,
         .colour = RGBA(20, 40, 80, 255),
         .colour2 = RGBA(120, 40, 80, 255),
         .p = {45.0f}},
        {.kind = UMBER_TURN, .element = 2, .x = 20, .y = 20, .w = 100, .h = 80, .p = {18.0f}, .ref = 2},
        {.kind = UMBER_FILL,
         .element = 2,
         .x = 20,
         .y = 20,
         .w = 100,
         .h = 80,
         .radii = {10, 10, 10, 10},
         .colour = RGBA(220, 80, 60, 255)},
        {.kind = UMBER_BORDER,
         .element = 2,
         .x = 20,
         .y = 20,
         .w = 100,
         .h = 80,
         .radii = {10, 10, 10, 10},
         .colour = RGBA(255, 255, 255, 220),
         .p = {3.0f}},
        {.kind = UMBER_IMAGE,
         .element = 2,
         .x = 140,
         .y = 20,
         .w = 64,
         .h = 64,
         .colour = RGBA(255, 255, 255, 255),
         .ref = 1},
        {.kind = UMBER_LENS, .element = 3, .x = 16, .y = 16, .w = 288, .h = 208, .radii = {16, 16, 16, 16}, .ref = 0},
        {.kind = UMBER_FILL,
         .element = 3,
         .x = 16,
         .y = 16,
         .w = 288,
         .h = 208,
         .radii = {16, 16, 16, 16},
         .colour = RGBA(30, 40, 60, 200)},
        {.kind = UMBER_TEXT,
         .element = 4,
         .x = 24,
         .y = 190,
         .w = 260,
         .h = 32,
         .colour = RGBA(255, 255, 255, 255),
         .p = {18.0f, 400.0f, 0.0f},
         .length = (uint32_t)strlen(label),
         .text = label},
        {.kind = UMBER_PUNCH, .element = 4, .x = 290, .y = 210, .w = 20, .h = 20},
    };
    umber_frame frame = {
        .commands = cmds,
        .count = (uint32_t)(sizeof cmds / sizeof *cmds),
        .lenses = &lens,
        .lens_count = 1,
        .clear = RGBA(12, 16, 24, 255),
    };
    umber_face face = {.path = font_path, .weight = 400};
    umber_capture cap = {
        .width = 320,
        .height = 240,
        .faces = &face,
        .face_count = 1,
        .images = &ci,
        .image_count = 1,
        .names = names,
        .name_count = 4,
        .frames = &frame,
        .frame_count = 1,
    };

    umber_autopsy_options aopts = {
        .rounds = 5,
        .warmup = 2,
        .seed = 0, /* exercise default seed round-trip */
        .glass = UMBER_GLASS_FULL,
        .profile_name = "vk13/full",
        .backend_desc = umber_vulkan_describe(b),
    };
    umber_autopsy_report rep_full = {0};
    assert(umber_autopsy_run(g, t, &cap, &aopts, &rep_full, why, sizeof why) == 1);
    /* Calling umber_finish(g, NULL) after umber_autopsy_run must remain safe. */
    assert(umber_finish(g, NULL) == 1);
    assert(rep_full.gpu_available && rep_full.gpu_samples == 5);
    assert(rep_full.full.gpu.p50_ns > 0.0);
    assert(rep_full.full.passes[UMBER_AUTOPSY_PASS_MAIN].p50_ns > 0.0);
    assert(rep_full.full.passes[UMBER_AUTOPSY_PASS_LENS_DOWN].p50_ns > 0.0);
    assert(rep_full.full.passes[UMBER_AUTOPSY_PASS_LENS_BLUR_X].p50_ns > 0.0);
    assert(rep_full.full.passes[UMBER_AUTOPSY_PASS_LENS_BLUR_Y].p50_ns > 0.0);

    bool saw_lens_prim = false, saw_fill_prim = false;
    for (uint32_t i = 0; i < rep_full.primitive_count; i++) {
        const umber_autopsy_primitive *p = &rep_full.primitives[i];
        if (p->kind == UMBER_LENS) {
            saw_lens_prim = true;
            assert(p->commands_removed == 2);
            assert(p->pass_breaks_delta == 1 && p->draws_delta >= 3);
        }
        if (p->kind == UMBER_FILL) {
            saw_fill_prim = true;
            assert(p->commands_removed == 2);
        }
    }
    assert(saw_lens_prim && saw_fill_prim);

    bool saw_glass_elem = false;
    for (uint32_t i = 0; i < rep_full.element_count; i++) {
        if (rep_full.elements[i].element == 3) {
            saw_glass_elem = true;
            assert(strcmp(rep_full.elements[i].name, "heavy-glass") == 0);
            assert(rep_full.elements[i].pass_breaks_delta == 1);
            assert(rep_full.elements[i].owned_gpu_ns > 0);
        }
    }
    assert(saw_glass_elem);

    /* JSON serialize -> parse round-trip preserves exact default seed and fields. */
    size_t jlen = umber_autopsy_json(&rep_full, NULL, 0);
    char *jbuf = malloc(jlen + 1);
    assert(jbuf != NULL && umber_autopsy_json(&rep_full, jbuf, jlen + 1) == jlen);
    umber_autopsy_report parsed = {0};
    assert(umber_autopsy_parse_json(jbuf, jlen, &parsed, why, sizeof why) == 1);
    assert(parsed.seed == rep_full.seed && parsed.gpu_available && parsed.gpu_samples == rep_full.gpu_samples);
    assert(parsed.width == rep_full.width && parsed.height == rep_full.height);
    assert(parsed.rounds == rep_full.rounds && parsed.primitive_count == rep_full.primitive_count);
    assert(parsed.element_count == rep_full.element_count);
    assert(fabs(parsed.full.gpu.p50_ns - rep_full.full.gpu.p50_ns) < 1.0);
    assert(strcmp(parsed.profile, rep_full.profile) == 0);
    free(jbuf);

    /* Compare full vs fallback glass and verify structural diff. */
    aopts.glass = UMBER_GLASS_FALLBACK;
    aopts.profile_name = "vk13/fallback";
    umber_autopsy_report rep_fb = {0};
    assert(umber_autopsy_run(g, t, &cap, &aopts, &rep_fb, why, sizeof why) == 1);
    assert(rep_fb.full.lenses == 0 && rep_fb.full.lens_fallbacks == 1);
    assert(rep_fb.full.passes[UMBER_AUTOPSY_PASS_LENS_DOWN].p50_ns == 0.0);

    umber_autopsy_diff_report diff = {0};
    assert(umber_autopsy_diff(&parsed, &rep_fb, &diff, why, sizeof why) == 1);
    assert(diff.gpu_available && diff.pass_breaks_delta == -1);
    assert(fabs(diff.full_gpu.delta_ns - (rep_fb.full.gpu.p50_ns - parsed.full.gpu.p50_ns)) < 1.0);

    /* Targeted --only filter check. */
    umber_autopsy_options fopts = {
        .rounds = 3,
        .warmup = 1,
        .no_elements = true,
        .no_primitives = true,
        .filter = {.only_kinds = 1u << UMBER_GRADIENT},
    };
    umber_autopsy_report rep_flt = {0};
    assert(umber_autopsy_run(g, t, &cap, &fopts, &rep_flt, why, sizeof why) == 1);
    assert(rep_flt.full.commands == 1 && rep_flt.full.kind_instances[UMBER_STAT_GRADIENT] == 1);
    assert(rep_flt.full.kind_instances[UMBER_STAT_LENS] == 0);

    umber_autopsy_free(&rep_flt);
    umber_autopsy_diff_free(&diff);
    umber_autopsy_free(&rep_fb);
    umber_autopsy_free(&parsed);
    umber_autopsy_free(&rep_full);

    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    puts("test_autopsy_ablation_json_and_diff OK");
}

/* Nested lens whose timed GPU passes overflow UMBER_MAX_ELEMENTS is reported by core and marked incomplete. */
static void test_overflow_pass_attribution_vulkan(void) {
    char why[512] = "";
    umber_vulkan_options vopts = {.frames_in_flight = 2, .validation = true, .cpu = true, .cpu_lenses = true};
    umber_backend *b = umber_vulkan_open(&vopts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 128, 128, why, sizeof why);
    assert(g != NULL && t != NULL);

    umber_command f0_cmd = {
        .kind = UMBER_FILL, .element = 9000, .x = 0, .y = 0, .w = 80.0f, .h = 80.0f, .colour = RGBA(40, 180, 90, 255)};
    umber_lens nested_lenses[2] = {
        {.deviation = 4.0f, .opacity = 1.0f, .backdrop = 513, .fallbacks = 1},
        {.deviation = 4.0f, .opacity = 1.0f, .backdrop = 1, .fallbacks = 0},
    };
    umber_command f1_cmds[514];
    for (uint32_t i = 0; i < 512; i++) {
        f1_cmds[i] = (umber_command){.kind = UMBER_FILL,
                                     .element = i + 1,
                                     .x = (float)(i % 32) * 2.0f,
                                     .y = (float)(i / 32) * 2.0f,
                                     .w = 2.0f,
                                     .h = 2.0f,
                                     .colour = RGBA(80, 90, 100, 255)};
    }
    f1_cmds[512] = (umber_command){.kind = UMBER_LENS, .element = 1, .x = 8, .y = 8, .w = 40, .h = 40, .ref = 0};
    f1_cmds[513] = (umber_command){.kind = UMBER_LENS, .element = 9000, .x = 12, .y = 12, .w = 32, .h = 32, .ref = 1};
    umber_frame frames[2] = {
        {.commands = &f0_cmd, .count = 1, .clear = RGBA(10, 12, 16, 255)},
        {.commands = f1_cmds, .count = 514, .lenses = nested_lenses, .lens_count = 2, .clear = RGBA(10, 12, 16, 255)},
    };
    umber_capture cap = {.width = 128, .height = 128, .frames = frames, .frame_count = 2};

    /* Direct draw + finish confirms 3 timed GPU passes for #9000 overflow credit_passes and report #9000. */
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_PASSES | UMBER_RECORD_LENSES);
    assert(umber_draw(g, t, &frames[1], rec) == 1 && umber_finish(g, rec) == 1);
    uint32_t passes_9000 = 0;
    for (uint32_t p = 0; p < rec->pass_count; p++) {
        if (rec->passes[p].element == 9000) {
            passes_9000++;
        }
    }
    assert(passes_9000 == 3);
    assert((rec->flags & UMBER_RECORD_ELEMENTS_OVERFLOW) != 0);
    const uint32_t *ov_ids = NULL;
    uint32_t ov_n = 0;
    assert(umber_overflow_elements(g, rec, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids != NULL && ov_ids[0] == 9000);

    /* Background target keeps its own overflow set independent of visible draws and profiles accurately. */
    umber_target *bg = umber_background_target(b, 128, 128, why, sizeof why);
    umber_record *rec_bg = calloc(1, sizeof *rec_bg);
    assert(bg != NULL && rec_bg != NULL);
    umber_command bg_f1[513];
    memcpy(bg_f1, f1_cmds, 512 * sizeof *f1_cmds);
    bg_f1[512] = (umber_command){
        .kind = UMBER_FILL, .element = 9100, .x = 0, .y = 0, .w = 4, .h = 4, .colour = RGBA(10, 20, 30, 255)};
    umber_frame bg_fr = {.commands = bg_f1, .count = 513, .clear = RGBA(10, 12, 16, 255)};
    assert(umber_draw(g, bg, &bg_fr, rec_bg) == 1 && umber_finish(g, rec_bg) == 1);
    assert(umber_overflow_elements(g, rec, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 9000);
    assert(umber_overflow_elements(g, rec_bg, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 9100);

    /* Reusing the visible record buffer for a background draw makes implicit umber_finish(g, NULL) fail cleanly,
     * while finishing the saved visible copy still attributes nested lens #9000 overflow. */
    umber_record *shared = calloc(1, sizeof *shared);
    umber_record *saved = calloc(1, sizeof *saved);
    assert(shared != NULL && saved != NULL);
    assert(umber_draw(g, t, &frames[1], shared) == 1);
    *saved = *shared;
    assert(umber_draw(g, bg, &bg_fr, shared) == 1);
    assert(umber_finish(g, NULL) == 0 && strstr(umber_error(g), "overwritten") != NULL);
    assert((shared->flags & UMBER_RECORD_GPU_TIMED) == 0);
    assert(umber_finish(g, saved) == 1);
    assert((saved->flags & UMBER_RECORD_GPU_TIMED) != 0 && (saved->flags & UMBER_RECORD_ELEMENTS_OVERFLOW) != 0);
    assert(umber_overflow_elements(g, saved, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 9000);
    assert(umber_overflow_elements(g, NULL, &ov_ids, &ov_n) == 1 && ov_n == 1 && ov_ids[0] == 9000);
    assert(umber_finish(g, shared) == 1);
    umber_forget_record(g, shared);
    free(shared);
    free(saved);
    free(rec_bg);
    umber_forget_record(g, rec);
    free(rec);

    /* Autopsy excludes #9000 from measured top-N on BOTH visible and background targets. */
    umber_autopsy_options top_opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .top_elements = 4, .no_primitives = true};
    umber_autopsy_report rep = {0};
    umber_target *targets[2] = {t, bg};
    for (int ti = 0; ti < 2; ti++) {
        assert(umber_autopsy_run(g, targets[ti], &cap, &top_opts, &rep, why, sizeof why) == 1);
        assert(rep.elements_truncated);
        for (uint32_t i = 0; i < rep.element_count; i++) {
            assert(rep.elements[i].element != 9000);
        }
        umber_autopsy_free(&rep);
    }

    umber_autopsy_options all_opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .all_elements = true, .no_primitives = true};
    for (int ti = 0; ti < 2; ti++) {
        assert(umber_autopsy_run(g, targets[ti], &cap, &all_opts, &rep, why, sizeof why) == 1);
        assert(rep.elements_truncated);
        bool saw_9000 = false;
        for (uint32_t i = 0; i < rep.element_count; i++) {
            if (rep.elements[i].element == 9000) {
                saw_9000 = true;
                assert(rep.elements[i].commands == 0 && rep.elements[i].instances == 0 && rep.elements[i].pixels == 0 &&
                       rep.elements[i].owned_gpu_ns == 0);
            }
        }
        assert(saw_9000);
        umber_autopsy_free(&rep);
    }

    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_target_close(bg);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    puts("test_overflow_pass_attribution_vulkan OK");
}

#ifdef UMBER_TEST_WRAP_CALLOC
void *__real_calloc(size_t nmemb, size_t size);
void *__real_realloc(void *ptr, size_t size);
void *__wrap_calloc(size_t nmemb, size_t size);
void *__wrap_realloc(void *ptr, size_t size);

static bool fail_ov_table_calloc;
static bool fail_ov_ids_realloc;
static bool fail_dup_sentinel_calloc;

void *__wrap_calloc(size_t nmemb, size_t size) {
    if (fail_ov_table_calloc && nmemb == 64 && size == sizeof(uint32_t)) {
        fail_ov_table_calloc = false;
        return NULL;
    }
    if (fail_dup_sentinel_calloc && nmemb == 4 && size == sizeof(uint32_t)) {
        fail_dup_sentinel_calloc = false;
        return NULL;
    }
    return __real_calloc(nmemb, size);
}

void *__wrap_realloc(void *ptr, size_t size) {
    if (fail_ov_ids_realloc && ptr == NULL && size == 32 * sizeof(uint32_t)) {
        fail_ov_ids_realloc = false;
        return NULL;
    }
    return __real_realloc(ptr, size);
}

static void test_overflow_oom_rejection(void) {
    char why[256] = "";
    umber_command big9000 = {
        .kind = UMBER_FILL, .element = 9000, .x = 0, .y = 0, .w = 200, .h = 200, .colour = RGBA(20, 200, 40, 255)};
    umber_command ov513[513];
    for (uint32_t i = 0; i < 512; i++) {
        ov513[i] = (umber_command){.kind = UMBER_FILL,
                                   .element = i + 1,
                                   .x = (float)(i % 32) * 2.0f,
                                   .y = (float)(i / 32) * 2.0f,
                                   .w = 2,
                                   .h = 2,
                                   .colour = RGBA(100, 100, 100, 255)};
    }
    ov513[512] = big9000;
    umber_frame frs[2] = {
        {.commands = &big9000, .count = 1},
        {.commands = ov513, .count = 513},
    };
    umber_capture cap = {.width = 256, .height = 256, .frames = frs, .frame_count = 2};

    for (int mode = 0; mode < 2; mode++) {
        mock_backend *m = calloc(1, sizeof *m);
        assert(m != NULL);
        m->base.ops = &MOCK_OPS;
        m->gpu_timed = true;
        umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(&m->base, 256, 256, why, sizeof why);
        umber_record *rec = calloc(1, sizeof *rec);
        assert(g != NULL && t != NULL && rec != NULL);
        umber_recording(g, UMBER_RECORD_ELEMENTS);

        fail_ov_table_calloc = (mode == 0);
        fail_ov_ids_realloc = (mode == 1);
        assert(umber_draw(g, t, &frs[1], rec) == 1 && umber_finish(g, rec) == 1);
        assert((rec->flags & UMBER_RECORD_ELEMENTS_OVERFLOW) != 0);
        const uint32_t *ids = NULL;
        uint32_t n = 0;
        assert(umber_overflow_elements(g, rec, &ids, &n) == 0 && n == 0 && ids == NULL);
        umber_forget_record(g, rec);
        free(rec);

        /* Autopsy must refuse incomplete overflow tracking instead of ranking partial #9000. */
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(&m->base);

        m = calloc(1, sizeof *m);
        assert(m != NULL);
        m->base.ops = &MOCK_OPS;
        m->gpu_timed = true;
        g = umber_open(&m->base, NULL, 0, why, sizeof why);
        t = umber_offscreen_target(&m->base, 256, 256, why, sizeof why);
        assert(g != NULL && t != NULL);
        fail_ov_table_calloc = (mode == 0);
        fail_ov_ids_realloc = (mode == 1);
        umber_autopsy_options opts = {
            .rounds = 1, .warmup = 0, .warmup_disabled = true, .top_elements = 4, .no_primitives = true};
        umber_autopsy_report rep = {0};
        assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 0);
        assert(strstr(why, "incomplete overflow") != NULL);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(&m->base);
    }

    /* Duplicate-sentinel differential probe OOM fails cleanly with zero leaks. */
    mock_backend *sm = calloc(1, sizeof *sm);
    assert(sm != NULL);
    sm->base.ops = &MOCK_OPS;
    sm->gpu_timed = true;
    umber *sg = umber_open(&sm->base, NULL, 0, why, sizeof why);
    umber_target *st = umber_offscreen_target(&sm->base, 64, 64, why, sizeof why);
    assert(sg != NULL && st != NULL);
    umber_material smat = umber_default_material();
    smat.transmission = 0.8f;
    umber_material_placement spl = umber_default_placement(0);
    spl.fallbacks = 2;
    umber_command scmds[4] = {
        {.kind = UMBER_MATERIAL, .element = 10, .x = 4, .y = 4, .w = 8, .h = 8},
        {.kind = UMBER_FILL, .element = 900, .x = 4, .y = 4, .w = 8, .h = 8, .colour = RGBA(10, 20, 30, 255)},
        {.kind = UMBER_FILL, .element = 900, .x = 4, .y = 4, .w = 8, .h = 8, .colour = RGBA(10, 20, 30, 255)},
        {.kind = UMBER_FILL, .element = 20, .x = 20, .y = 20, .w = 8, .h = 8, .colour = RGBA(40, 50, 60, 255)},
    };
    umber_frame sfr = {
        .commands = scmds,
        .count = 4,
        .materials = &smat,
        .material_count = 1,
        .placements = &spl,
        .placement_count = 1,
    };
    umber_capture scap = {.width = 64, .height = 64, .frames = &sfr, .frame_count = 1};
    uint32_t sdrop = 900;
    umber_autopsy_options sopts = {
        .rounds = 1,
        .warmup = 0,
        .warmup_disabled = true,
        .no_primitives = true,
        .all_elements = true,
        .filter = {.without_elements = &sdrop, .without_element_count = 1},
    };
    umber_autopsy_report srep = {0};
    fail_dup_sentinel_calloc = true;
    assert(umber_autopsy_run(sg, st, &scap, &sopts, &srep, why, sizeof why) == 0);
    assert(!fail_dup_sentinel_calloc && strstr(why, "out of memory probing sentinels") != NULL);
    umber_target_close(st);
    umber_close(sg);
    umber_backend_close(&sm->base);
    puts("test_overflow_oom_rejection OK");
}
#endif

static void write_small_text(const char *path, const char *text) {
    FILE *fp = fopen(path, "wb");
    assert(fp != NULL);
    assert(fwrite(text, 1, strlen(text), fp) == strlen(text));
    assert(fclose(fp) == 0);
}

static void test_interleaved_clock_overdraw_and_untagged(const char *font_path, const char *dir) {
    char clk_hz[512], clk_khz[512], clk_dpm[512];
    snprintf(clk_hz, sizeof clk_hz, "%s/clk_hz.txt", dir);
    snprintf(clk_khz, sizeof clk_khz, "%s/clk_khz.txt", dir);
    snprintf(clk_dpm, sizeof clk_dpm, "%s/clk_dpm.txt", dir);
    write_small_text(clk_hz, "500000000\n");
    write_small_text(clk_khz, "250000\n");
    write_small_text(clk_dpm, "0: 300Mhz \n1: 1450Mhz *\n");
    assert(fabs(umber_autopsy_sample_gpu_mhz(clk_hz) - 500.0) < 0.01);
    assert(fabs(umber_autopsy_sample_gpu_mhz(clk_khz) - 250.0) < 0.01);
    assert(fabs(umber_autopsy_sample_gpu_mhz(clk_dpm) - 1450.0) < 0.01);

    char why[512] = "";
    umber_vulkan_options vopts = {.frames_in_flight = 2, .validation = true, .cpu = true, .cpu_lenses = true};
    umber_backend *b = umber_vulkan_open(&vopts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 200, 120, why, sizeof why);
    assert(g != NULL && t != NULL);

    umber_lens lens = {
        .deviation = 8.0f,
        .reach = 6.0f,
        .band = 10.0f,
        .scatter = 1.0f,
        .vivid = 0.1f,
        .opacity = 1.0f,
        .tint = {0.9f, 0.95f, 1.0f, 0.2f},
        .backdrop = 1,
        .fallbacks = 1,
    };
    umber_command tagged_cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 200, .h = 120, .colour = RGBA(30, 40, 60, 255)},
        {.kind = UMBER_LENS, .element = 2, .x = 20, .y = 20, .w = 160, .h = 80, .radii = {12, 12, 12, 12}, .ref = 0},
        {.kind = UMBER_FILL,
         .element = 2,
         .x = 20,
         .y = 20,
         .w = 160,
         .h = 80,
         .radii = {12, 12, 12, 12},
         .colour = RGBA(40, 50, 70, 220)},
    };
    umber_frame tagged_fr = {.commands = tagged_cmds, .count = 3, .lenses = &lens, .lens_count = 1};
    umber_face face = {.path = font_path, .weight = 400};
    umber_capture cap = {
        .width = 200, .height = 120, .faces = &face, .face_count = 1, .frames = &tagged_fr, .frame_count = 1};

    umber_autopsy_slot slots[2] = {
        {.core = g,
         .target = t,
         .options = {.rounds = 3,
                     .warmup = 1,
                     .glass = UMBER_GLASS_FULL,
                     .profile_name = "vk13/full",
                     .gpu_clock_path = clk_hz}},
        {.core = g,
         .target = t,
         .options = {.rounds = 3,
                     .warmup = 1,
                     .glass = UMBER_GLASS_FALLBACK,
                     .profile_name = "vk13/fallback",
                     .gpu_clock_path = clk_khz}},
    };
    umber_autopsy_report reps[2] = {0};
    assert(umber_autopsy_run_interleaved(slots, 2, &cap, reps, why, sizeof why) == 1);
    assert(reps[0].has_tagged_elements && reps[1].has_tagged_elements);
    assert(reps[0].clock_available && fabs(reps[0].gpu_clock_p50_mhz - 500.0) < 0.01);
    assert(reps[1].clock_available && fabs(reps[1].gpu_clock_p50_mhz - 250.0) < 0.01);
    assert(reps[0].full.lenses == 1 && reps[1].full.lenses == 0 && reps[1].full.lens_fallbacks == 1);
    assert(reps[0].full_gpu_cycles > 0.0 && reps[1].full_gpu_cycles > 0.0);
    assert(reps[0].scene_cycles_available && reps[1].scene_cycles_available);

    size_t jlen = umber_autopsy_json(&reps[0], NULL, 0);
    char *jbuf = malloc(jlen + 1);
    assert(jbuf != NULL && umber_autopsy_json(&reps[0], jbuf, jlen + 1) == jlen);
    assert(strstr(jbuf, "\"overdraw_x\":") != NULL && strstr(jbuf, "\"has_tagged_elements\":true") != NULL);
    umber_autopsy_report parsed = {0};
    assert(umber_autopsy_parse_json(jbuf, jlen, &parsed, why, sizeof why) == 1);
    assert(parsed.clock_available && fabs(parsed.gpu_clock_p50_mhz - 500.0) < 0.01 && parsed.has_tagged_elements);
    free(jbuf);

    umber_autopsy_diff_report diff = {0};
    assert(umber_autopsy_diff(&parsed, &reps[1], &diff, why, sizeof why) == 1);
    assert(diff.clock_available && diff.dvfs_warning && fabs(diff.clock_drift_pct - (-50.0)) < 0.01);
    assert(diff.full_gpu_cycles.has_pct);
    umber_autopsy_diff_free(&diff);
    umber_autopsy_free(&parsed);
    umber_autopsy_free(&reps[0]);
    umber_autopsy_free(&reps[1]);

    umber_command untagged_cmds[] = {
        {.kind = UMBER_FILL, .element = 0, .w = 200, .h = 120, .colour = RGBA(30, 40, 60, 255)},
    };
    umber_frame untagged_fr = {.commands = untagged_cmds, .count = 1};
    umber_capture ucap = {.width = 200, .height = 120, .frames = &untagged_fr, .frame_count = 1};
    umber_autopsy_options uopts = {.rounds = 2, .warmup = 1};
    umber_autopsy_report urep = {0};
    assert(umber_autopsy_run(g, t, &ucap, &uopts, &urep, why, sizeof why) == 1);
    assert(!urep.has_tagged_elements && urep.element_count == 0);
    umber_autopsy_free(&urep);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    puts("test_interleaved_clock_overdraw_and_untagged OK");
}

static void test_paired_cycles_and_long_clock_path(const char *dir) {
    char why[256] = "";
    char clk_path[512];
    snprintf(clk_path, sizeof clk_path, "%s/paired_clk.txt", dir);

    mock_backend *m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &MOCK_OPS;
    m->gpu_timed = true;
    umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&m->base, 256, 256, why, sizeof why);
    assert(g != NULL && t != NULL);
    m->watch_target = t;

    umber_command cmd = {
        .kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 40, .h = 40, .colour = RGBA(200, 80, 40, 255)};
    umber_frame fr = {.commands = &cmd, .count = 1};
    umber_capture cap = {.width = 256, .height = 256, .frames = &fr, .frame_count = 1};

    /* 1. Variable-frequency paired observations for both full and floor:
     * Full:  (100ns, 1000MHz)=100 cyc, (200ns, 900MHz)=180 cyc, (300ns, 100MHz)=30 cyc -> median 100 (not 180).
     * Floor: (40ns, 600MHz)=24 cyc,    (40ns, 850MHz)=34 cyc,   (40ns, 200MHz)=8 cyc
     * Scene: [76, 146, 22] -> median 76 (not 160*0.9=144 and not full-clock-only 60). */
    write_small_text(clk_path, "1000000000\n");
    m->clock_script_path = clk_path;
    m->clock_step = 0;
    const char *full_and_floor_clks[6] = {
        "1000000000\n", "200000000\n", "1600000000\n", "100000000\n", "100000000\n", "300000000\n",
    };
    memcpy(m->clock_script, full_and_floor_clks, sizeof full_and_floor_clks);
    umber_autopsy_options opts = {
        .rounds = 3,
        .warmup = 0,
        .warmup_disabled = true,
        .no_primitives = true,
        .no_elements = true,
        .seed = 3,
        .gpu_clock_path = clk_path,
    };
    umber_autopsy_report paired = {0};
    assert(umber_autopsy_run(g, t, &cap, &opts, &paired, why, sizeof why) == 1);
    assert(m->clock_step == 6);
    assert(paired.clock_available && paired.paired_cycles && paired.scene_cycles_available && paired.dvfs_drift);
    assert(fabs(paired.full.gpu.p50_ns - 200.0) < 1e-6);
    assert(fabs(paired.gpu_clock_p50_mhz - 900.0) < 1e-6);
    assert(fabs(paired.full_gpu_cycles - 100.0) < 1e-6);
    assert(fabs(paired.scene_gpu_cycles - 76.0) < 1e-6);

    /* 1b. Legacy saved JSON (lacking cycles_method) vs paired report suppresses cycle deltas, while
     * legacy-vs-legacy stays comparable, and malformed missing/null cycle fields are rejected. */
    size_t plen_j = umber_autopsy_json(&paired, NULL, 0);
    char *pjson = malloc(plen_j + 1);
    assert(pjson != NULL && umber_autopsy_json(&paired, pjson, plen_j + 1) == plen_j);
    assert(strstr(pjson, "\"cycles_method\":\"paired\"") != NULL);
    const char *clk_start = strstr(pjson, "\"clock\":{");
    const char *clk_end = clk_start != NULL ? strstr(clk_start, "},\"full\":") : NULL;
    assert(clk_start != NULL && clk_end != NULL);
    size_t prefix_len = (size_t)(clk_start - pjson);
    const char *suffix = clk_end + 1;
    size_t suffix_len = strlen(suffix);

    const char *legacy_clk =
        "\"clock\":{\"available\":true,\"p50_mhz\":900.000,\"min_mhz\":100.000,\"max_mhz\":1000.000,"
        "\"dvfs_drift\":true,\"full_gpu_cycles\":180.000,\"scene_gpu_cycles\":144.000}";
    size_t lcap = prefix_len + strlen(legacy_clk) + suffix_len + 1;
    char *ljson = malloc(lcap);
    assert(ljson != NULL);
    memcpy(ljson, pjson, prefix_len);
    memcpy(ljson + prefix_len, legacy_clk, strlen(legacy_clk));
    memcpy(ljson + prefix_len + strlen(legacy_clk), suffix, suffix_len + 1);

    umber_autopsy_report legacy = {0};
    assert(umber_autopsy_parse_json(ljson, strlen(ljson), &legacy, why, sizeof why) == 1);
    assert(legacy.clock_available && !legacy.paired_cycles && legacy.scene_cycles_available);
    assert(fabs(legacy.full_gpu_cycles - 180.0) < 1e-3 && fabs(legacy.scene_gpu_cycles - 144.0) < 1e-3);

    umber_autopsy_diff_report mdiff = {0};
    assert(umber_autopsy_diff(&legacy, &paired, &mdiff, why, sizeof why) == 1);
    assert(mdiff.clock_available && fabs(mdiff.clock_drift_pct) < 1e-6);
    assert(!mdiff.full_cycles_available && !mdiff.base_full_cycles_available && !mdiff.candidate_full_cycles_available);
    assert(!mdiff.scene_cycles_available && !mdiff.base_scene_cycles_available &&
           !mdiff.candidate_scene_cycles_available);
    assert(!mdiff.full_gpu_cycles.has_pct && mdiff.full_gpu_cycles.delta_ns == 0.0);
    assert(!mdiff.scene_gpu_cycles.has_pct && mdiff.scene_gpu_cycles.delta_ns == 0.0);
    size_t mdlen = umber_autopsy_diff_json(&mdiff, NULL, 0);
    char *mdbuf = malloc(mdlen + 1);
    assert(mdbuf != NULL && umber_autopsy_diff_json(&mdiff, mdbuf, mdlen + 1) == mdlen);
    assert(strstr(mdbuf, "\"full_gpu_cycles\":{\"comparable\":false,\"base_ns\":null,\"candidate_ns\":null,"
                         "\"delta_ns\":null,\"delta_us\":null,\"delta_pct\":null}") != NULL);
    assert(strstr(mdbuf, "\"scene_gpu_cycles\":{\"comparable\":false,\"base_ns\":null,\"candidate_ns\":null,"
                         "\"delta_ns\":null,\"delta_us\":null,\"delta_pct\":null}") != NULL);
    free(mdbuf);
    umber_autopsy_diff_free(&mdiff);

    assert(umber_autopsy_diff(&paired, &legacy, &mdiff, why, sizeof why) == 1);
    assert(!mdiff.full_cycles_available && !mdiff.scene_cycles_available);
    assert(!mdiff.full_gpu_cycles.has_pct && !mdiff.scene_gpu_cycles.has_pct);
    umber_autopsy_diff_free(&mdiff);

    assert(umber_autopsy_diff(&legacy, &legacy, &mdiff, why, sizeof why) == 1);
    assert(mdiff.full_cycles_available && mdiff.scene_cycles_available);
    assert(mdiff.full_gpu_cycles.has_pct && mdiff.scene_gpu_cycles.has_pct);
    umber_autopsy_diff_free(&mdiff);
    umber_autopsy_free(&legacy);
    free(ljson);

    const char *bad_clks[] = {
        "\"clock\":{\"available\":true,\"p50_mhz\":900.000,\"min_mhz\":100.000,\"max_mhz\":1000.000,"
        "\"dvfs_drift\":true,\"cycles_method\":\"paired\",\"scene_cycles_available\":true,\"scene_gpu_cycles\":76.000}",
        "\"clock\":{\"available\":true,\"p50_mhz\":900.000,\"min_mhz\":100.000,\"max_mhz\":1000.000,"
        "\"dvfs_drift\":true,\"cycles_method\":\"paired\",\"full_gpu_cycles\":null,"
        "\"scene_cycles_available\":false,\"scene_gpu_cycles\":null}",
        "\"clock\":{\"available\":true,\"p50_mhz\":900.000,\"min_mhz\":100.000,\"max_mhz\":1000.000,"
        "\"dvfs_drift\":true,\"cycles_method\":\"paired\",\"full_gpu_cycles\":100.000,\"scene_cycles_available\":true}",
        "\"clock\":{\"available\":true,\"p50_mhz\":900.000,\"min_mhz\":100.000,\"max_mhz\":1000.000,"
        "\"dvfs_drift\":true,\"cycles_method\":\"paired\",\"full_gpu_cycles\":100.000,"
        "\"scene_cycles_available\":true,\"scene_gpu_cycles\":null}",
        "\"clock\":{\"available\":true,\"p50_mhz\":900.000,\"min_mhz\":100.000,\"max_mhz\":1000.000,"
        "\"dvfs_drift\":true,\"cycles_method\":\"bogus\",\"full_gpu_cycles\":100.000,"
        "\"scene_cycles_available\":false,\"scene_gpu_cycles\":null}",
        "\"clock\":{\"available\":true,\"p50_mhz\":900.000,\"min_mhz\":100.000,\"max_mhz\":1000.000,"
        "\"dvfs_drift\":true,\"cycles_method\":null,\"full_gpu_cycles\":100.000,"
        "\"scene_cycles_available\":false,\"scene_gpu_cycles\":null}",
    };
    for (size_t i = 0; i < sizeof bad_clks / sizeof *bad_clks; i++) {
        size_t bcap = prefix_len + strlen(bad_clks[i]) + suffix_len + 1;
        char *bjson = malloc(bcap);
        assert(bjson != NULL);
        memcpy(bjson, pjson, prefix_len);
        memcpy(bjson + prefix_len, bad_clks[i], strlen(bad_clks[i]));
        memcpy(bjson + prefix_len + strlen(bad_clks[i]), suffix, suffix_len + 1);
        umber_autopsy_report bad_rep = {0};
        assert(umber_autopsy_parse_json(bjson, strlen(bjson), &bad_rep, why, sizeof why) == 0);
        free(bjson);
    }
    free(pjson);

    /* 2. Missing floor clock keeps full paired cycles valid and leaves scene cycles unavailable. */
    write_small_text(clk_path, "1000000000\n");
    m->clock_step = 0;
    const char *missing_floor_clks[6] = {
        "1000000000\n", "200000000\n", "1600000000\n", "100000000\n", "100000000\n", "0\n",
    };
    memcpy(m->clock_script, missing_floor_clks, sizeof missing_floor_clks);
    umber_autopsy_report no_floor = {0};
    assert(umber_autopsy_run(g, t, &cap, &opts, &no_floor, why, sizeof why) == 1);
    assert(m->clock_step == 6);
    assert(no_floor.clock_available && !no_floor.scene_cycles_available);
    assert(fabs(no_floor.full_gpu_cycles - 100.0) < 1e-6);
    assert(no_floor.scene_gpu_cycles == 0.0);

    size_t jlen = umber_autopsy_json(&no_floor, NULL, 0);
    char *jbuf = malloc(jlen + 1);
    assert(jbuf != NULL && umber_autopsy_json(&no_floor, jbuf, jlen + 1) == jlen);
    assert(strstr(jbuf, "\"scene_cycles_available\":false,\"scene_gpu_cycles\":null") != NULL);
    umber_autopsy_report parsed = {0};
    assert(umber_autopsy_parse_json(jbuf, jlen, &parsed, why, sizeof why) == 1);
    assert(parsed.clock_available && !parsed.scene_cycles_available);
    assert(fabs(parsed.full_gpu_cycles - 100.0) < 1e-3 && parsed.scene_gpu_cycles == 0.0);
    free(jbuf);

    umber_autopsy_diff_report diff = {0};
    assert(umber_autopsy_diff(&parsed, &paired, &diff, why, sizeof why) == 1);
    assert(diff.clock_available && diff.full_gpu_cycles.has_pct);
    assert(!diff.base_scene_cycles_available && diff.candidate_scene_cycles_available && !diff.scene_cycles_available);
    assert(!diff.scene_gpu_cycles.has_pct);
    size_t dlen = umber_autopsy_diff_json(&diff, NULL, 0);
    char *dbuf = malloc(dlen + 1);
    assert(dbuf != NULL && umber_autopsy_diff_json(&diff, dbuf, dlen + 1) == dlen);
    assert(strstr(dbuf, "\"scene_gpu_cycles\":{\"comparable\":false,\"base_ns\":null,") != NULL);
    free(dbuf);
    umber_autopsy_diff_free(&diff);
    umber_autopsy_free(&parsed);
    umber_autopsy_free(&no_floor);
    umber_autopsy_free(&paired);

    /* 3. Missing full clock leaves both full and scene cycles unavailable. */
    write_small_text(clk_path, "1000000000\n");
    m->clock_step = 0;
    const char *missing_full_clks[6] = {
        "1000000000\n", "200000000\n", "1600000000\n", "100000000\n", "0\n", "300000000\n",
    };
    memcpy(m->clock_script, missing_full_clks, sizeof missing_full_clks);
    umber_autopsy_report no_full = {0};
    assert(umber_autopsy_run(g, t, &cap, &opts, &no_full, why, sizeof why) == 1);
    assert(!no_full.clock_available && !no_full.scene_cycles_available);
    assert(no_full.full_gpu_cycles == 0.0 && no_full.scene_gpu_cycles == 0.0);
    umber_autopsy_free(&no_full);

    /* 4. Override GPU clock paths longer than 256 bytes are preserved without truncation. */
    m->clock_script_path = NULL;
    char long_dir[600];
    int n = snprintf(long_dir, sizeof long_dir, "%s", dir);
    assert(n > 0 && (size_t)n < sizeof long_dir);
    for (int depth = 0; depth < 7; depth++) {
        size_t cur = strlen(long_dir);
        int add = snprintf(long_dir + cur, sizeof long_dir - cur, "/gpu_clock_nested_segment_%02d_padding_extra_chars",
                           depth);
        assert(add > 0 && cur + (size_t)add < sizeof long_dir);
        assert(mkdir(long_dir, 0700) == 0);
    }
    char long_path[700];
    int plen = snprintf(long_path, sizeof long_path, "%s/cur_freq_override.txt", long_dir);
    assert(plen > 313 && (size_t)plen < sizeof long_path);
    write_small_text(long_path, "800000000\n");
    assert(fabs(umber_autopsy_sample_gpu_mhz(long_path) - 800.0) < 0.01);

    opts.gpu_clock_path = long_path;
    umber_autopsy_report long_rep = {0};
    assert(umber_autopsy_run(g, t, &cap, &opts, &long_rep, why, sizeof why) == 1);
    assert(long_rep.clock_available && long_rep.scene_cycles_available);
    assert(fabs(long_rep.gpu_clock_p50_mhz - 800.0) < 0.01);
    assert(long_rep.full_gpu_cycles > 0.0 && long_rep.scene_gpu_cycles > 0.0);
    umber_autopsy_free(&long_rep);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);
    puts("test_paired_cycles_and_long_clock_path OK");
}

static uint32_t get_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool material_eq_exact(const umber_material *a, const umber_material *b) {
    return memcmp(a->base_colour, b->base_colour, sizeof a->base_colour) == 0 && a->metallic == b->metallic &&
           a->roughness == b->roughness && memcmp(a->emission, b->emission, sizeof a->emission) == 0 &&
           a->emission_glow == b->emission_glow && a->transmission == b->transmission && a->frost == b->frost &&
           a->frost_space == b->frost_space && a->refraction == b->refraction && a->ior == b->ior &&
           memcmp(a->absorption, b->absorption, sizeof a->absorption) == 0 && a->rim_band == b->rim_band &&
           a->rim_curve == b->rim_curve && a->edge_gain == b->edge_gain && a->rim_scatter == b->rim_scatter &&
           a->rim_softness == b->rim_softness && a->vivid == b->vivid &&
           memcmp(a->tint, b->tint, sizeof a->tint) == 0 && a->light_anchor == b->light_anchor &&
           memcmp(a->rim_light_colour, b->rim_light_colour, sizeof a->rim_light_colour) == 0 &&
           memcmp(a->rim_light_colour2, b->rim_light_colour2, sizeof a->rim_light_colour2) == 0 &&
           a->rim_light_width == b->rim_light_width && a->rim_light_angle == b->rim_light_angle &&
           a->rim_light_tail == b->rim_light_tail && a->studio_gain == b->studio_gain && a->elevation == b->elevation &&
           a->bulge == b->bulge && memcmp(a->fallback_colour, b->fallback_colour, sizeof a->fallback_colour) == 0 &&
           a->flags == b->flags;
}

static bool placement_eq_exact(const umber_material_placement *a, const umber_material_placement *b) {
    return a->material == b->material && a->backdrop == b->backdrop && a->fallbacks == b->fallbacks &&
           a->flags == b->flags && a->opacity == b->opacity && a->fold == b->fold && a->waist == b->waist &&
           a->span == b->span && memcmp(a->tint, b->tint, sizeof a->tint) == 0 &&
           memcmp(a->rim_light_colour, b->rim_light_colour, sizeof a->rim_light_colour) == 0 &&
           memcmp(a->rim_light_colour2, b->rim_light_colour2, sizeof a->rim_light_colour2) == 0 &&
           a->rim_light_angle == b->rim_light_angle && a->reflect_sources == b->reflect_sources;
}

static bool lens_eq_exact(const umber_lens *a, const umber_lens *b) {
    return a->deviation == b->deviation && a->reach == b->reach && a->band == b->band && a->scatter == b->scatter &&
           a->vivid == b->vivid && a->opacity == b->opacity && a->fold == b->fold && a->waist == b->waist &&
           a->span == b->span && memcmp(a->tint, b->tint, sizeof a->tint) == 0 && a->backdrop == b->backdrop &&
           a->fallbacks == b->fallbacks && a->rim_curve == b->rim_curve && a->reflect_sources == b->reflect_sources;
}

static bool studio_eq_exact(const umber_studio *a, const umber_studio *b) {
    if (a->light_count != b->light_count) {
        return false;
    }
    for (int i = 0; i < UMBER_MAX_STUDIO_LIGHTS; i++) {
        if (memcmp(a->lights[i].dir, b->lights[i].dir, sizeof a->lights[i].dir) != 0 ||
            memcmp(a->lights[i].right, b->lights[i].right, sizeof a->lights[i].right) != 0 ||
            a->lights[i].half_angle_x != b->lights[i].half_angle_x ||
            a->lights[i].half_angle_y != b->lights[i].half_angle_y ||
            memcmp(a->lights[i].radiance, b->lights[i].radiance, sizeof a->lights[i].radiance) != 0) {
            return false;
        }
    }
    return memcmp(a->ambient_zenith, b->ambient_zenith, sizeof a->ambient_zenith) == 0 &&
           memcmp(a->ambient_horizon, b->ambient_horizon, sizeof a->ambient_horizon) == 0 &&
           memcmp(a->ambient_nadir, b->ambient_nadir, sizeof a->ambient_nadir) == 0 &&
           memcmp(a->shadow_dir, b->shadow_dir, sizeof a->shadow_dir) == 0 &&
           a->shadow_blur_scale == b->shadow_blur_scale && a->shadow_alpha == b->shadow_alpha;
}

static void test_v3_capture_roundtrip_and_negative(const char *font_path, const char *dir) {
    char path[512], bad_path[512], why[256] = "";
    snprintf(path, sizeof path, "%s/v3_roundtrip.umbf", dir);
    snprintf(bad_path, sizeof bad_path, "%s/v3_bad.umbf", dir);

    uint8_t img2[4 * 4 * 4], img5[4 * 4 * 4];
    fill_img(img2, 4, 4, 10, 120, 220);
    fill_img(img5, 4, 4, 220, 110, 30);
    umber_capture_image imgs[2] = {
        {.ref = 5, .width = 4, .height = 4, .rgba = img5},
        {.ref = 2, .width = 4, .height = 4, .rgba = img2},
    };
    umber_face faces[2] = {
        {.path = font_path, .weight = 400, .family = 0, .group = 0},
        {.path = font_path, .weight = 700, .family = 2, .group = 1},
    };
    umber_capture_name names[2] = {{10, "mat-opaque"}, {11, "mat-glass"}};

    umber_material mats[2];
    mats[0] = (umber_material){
        .base_colour = {0.25f, 0.35f, 0.55f, 0.95f},
        .metallic = 0.8f,
        .roughness = 0.22f,
        .emission = {0.1f, 0.2f, 0.3f, 0.5f},
        .emission_glow = 4.0f,
        .transmission = 0.0f,
        .frost = 0.0f,
        .frost_space = UMBER_FROST_LINEAR,
        .refraction = 0.0f,
        .ior = 1.48f,
        .absorption = {0.02f, 0.04f, 0.06f, 0.0f},
        .rim_band = 8.0f,
        .rim_curve = 0.25f,
        .edge_gain = 0.3f,
        .rim_scatter = 1.2f,
        .vivid = 0.1f,
        .tint = {0.9f, 0.92f, 0.95f, 0.15f},
        .light_anchor = UMBER_ANCHOR_ELEMENT,
        .rim_light_colour = {1.0f, 0.95f, 0.9f, 0.6f},
        .rim_light_colour2 = {0.7f, 0.8f, 1.0f, 0.35f},
        .rim_light_width = 2.5f,
        .rim_light_angle = 135.0f,
        .rim_light_tail = 0.45f,
        .studio_gain = 1.25f,
        .elevation = 8.0f,
        .bulge = 0.35f,
        .fallback_colour = {0.2f, 0.25f, 0.35f, 1.0f},
        .flags = UMBER_MATERIAL_FLAG_ANCHOR_ELEMENT | UMBER_MATERIAL_FLAG_MITRED_CORNERS,
    };
    mats[1] = (umber_material){
        .base_colour = {0.95f, 0.98f, 1.0f, 0.15f},
        .metallic = 0.0f,
        .roughness = 0.1f,
        .emission = {0.0f, 0.0f, 0.0f, 0.0f},
        .emission_glow = 0.0f,
        .transmission = 0.92f,
        .frost = 9.0f,
        .frost_space = UMBER_FROST_EXACT,
        .refraction = 7.5f,
        .ior = 1.52f,
        .absorption = {0.01f, 0.02f, 0.03f, 0.0f},
        .rim_band = 14.0f,
        .rim_curve = 0.7f,
        .edge_gain = 0.4f,
        .rim_scatter = 1.8f,
        .vivid = 0.22f,
        .tint = {0.92f, 0.96f, 1.0f, 0.24f},
        .light_anchor = UMBER_ANCHOR_SCREEN,
        .rim_light_colour = {1.0f, 1.0f, 1.0f, 0.7f},
        .rim_light_colour2 = {0.75f, 0.88f, 1.0f, 0.45f},
        .rim_light_width = 1.75f,
        .rim_light_angle = 150.0f,
        .rim_light_tail = 0.55f,
        .studio_gain = 1.05f,
        .elevation = 5.0f,
        .bulge = 0.42f,
        .fallback_colour = {0.18f, 0.24f, 0.36f, 0.85f},
        .flags = UMBER_MATERIAL_FLAG_EXACT,
    };
    umber_material_placement pls[2] = {
        {
            .material = 0,
            .backdrop = 0,
            .fallbacks = 0,
            .flags = UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE,
            .opacity = 1.0f,
            .fold = 0.2f,
            .waist = 12.0f,
            .span = 24.0f,
            .tint = {0.8f, 0.85f, 0.9f, 0.2f},
            .rim_light_colour = {1.0f, 0.9f, 0.8f, 0.55f},
            .rim_light_colour2 = {0.6f, 0.7f, 1.0f, 0.3f},
            .rim_light_angle = 115.0f,
        },
        {
            .material = 1,
            .backdrop = 3,
            .fallbacks = 1,
            .flags = UMBER_MATERIAL_FLAG_TINT_OVERRIDE | UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE,
            .opacity = 0.95f,
            .tint = {0.88f, 0.94f, 1.0f, 0.28f},
            .rim_light_colour = {1.0f, 1.0f, 1.0f, 0.75f},
            .rim_light_colour2 = {0.72f, 0.84f, 1.0f, 0.42f},
            .rim_light_angle = 160.0f,
        },
    };
    umber_studio studio = umber_default_studio();
    studio.light_count = 3;
    studio.lights[2] = (umber_material_light){
        .dir = {0.2f, -0.8f, 0.55f},
        .right = {0.9f, 0.1f, -0.4f},
        .half_angle_x = 0.25f,
        .half_angle_y = 0.18f,
        .radiance = {0.9f, 0.85f, 1.1f},
    };
    studio.ambient_zenith[0] = 0.31f;
    studio.shadow_blur_scale = 1.75f;
    studio.shadow_alpha = 0.33f;

    const char *t0 = "Fam2";
    const char *t1 = "Fam0";
    umber_command f0_cmds[6] = {
        {.kind = UMBER_IMAGE, .element = 1, .x = 0, .y = 0, .w = 40, .h = 40, .colour = UINT32_MAX, .ref = 5},
        {.kind = UMBER_TEXT,
         .element = 2,
         .x = 4,
         .y = 4,
         .w = 80,
         .h = 20,
         .colour = UINT32_MAX,
         .p = {14.0f, 700.0f, 0.0f},
         .ref = 2,
         .length = 4,
         .text = t0},
        {.kind = UMBER_MATERIAL, .element = 10, .x = 10, .y = 10, .w = 80, .h = 40, .radii = {8, 8, 8, 8}, .ref = 0},
        {.kind = UMBER_MATERIAL,
         .element = 11,
         .x = 20,
         .y = 60,
         .w = 120,
         .h = 50,
         .radii = {12, 12, 12, 12},
         .ref = 1},
        {.kind = UMBER_FILL, .element = 11, .x = 20, .y = 60, .w = 120, .h = 50, .colour = RGBA(30, 40, 60, 220)},
        {.kind = UMBER_IMAGE, .element = 1, .x = 140, .y = 0, .w = 20, .h = 20, .colour = UINT32_MAX, .ref = 2},
    };
    umber_command f1_cmds[2] = {
        {.kind = UMBER_TEXT,
         .element = 2,
         .x = 4,
         .y = 4,
         .w = 80,
         .h = 20,
         .colour = UINT32_MAX,
         .p = {14.0f, 400.0f, 0.0f},
         .ref = 0,
         .length = 4,
         .text = t1},
        {.kind = UMBER_IMAGE, .element = 1, .x = 0, .y = 0, .w = 20, .h = 20, .colour = UINT32_MAX, .ref = 5},
    };
    umber_frame frames[2] = {
        {.commands = f0_cmds,
         .count = 6,
         .clear = RGBA(10, 14, 20, 255),
         .materials = mats,
         .material_count = 2,
         .placements = pls,
         .placement_count = 2,
         .studio = &studio},
        {.commands = f1_cmds, .count = 2, .clear = RGBA(12, 16, 22, 255)},
    };
    umber_capture src = {
        .width = 200,
        .height = 140,
        .faces = faces,
        .face_count = 2,
        .images = imgs,
        .image_count = 2,
        .names = names,
        .name_count = 2,
        .frames = frames,
        .frame_count = 2,
    };

    assert(umber_capture_write(path, &src, why, sizeof why) == 1);
    FILE *fp = fopen(path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long sz = ftell(fp);
    assert(sz > 100);
    rewind(fp);
    uint8_t *raw = malloc((size_t)sz + 1);
    assert(raw != NULL && fread(raw, 1, (size_t)sz, fp) == (size_t)sz && fclose(fp) == 0);

    /* Verify v3 header & self-describing v3 metadata section bytes directly. */
    assert(get_le32(raw + 4) == UMBER_CAPTURE_VERSION_V3);
    assert(get_le32(raw + 48) == 36u + 4u * 4u); /* 2 families + 2 images */
    assert(get_le32(raw + 52) == UMBER_VERSION_MAJOR && get_le32(raw + 56) == UMBER_VERSION_MINOR &&
           get_le32(raw + 60) == UMBER_VERSION_PATCH && get_le32(raw + 64) == UMBER_VERSION_TWEAK);
    assert(get_le32(raw + 68) == 196u && get_le32(raw + 72) == 84u && get_le32(raw + 76) == 232u);
    assert(get_le32(raw + 80) == 2u && get_le32(raw + 84) == 0u && get_le32(raw + 88) == 2u);
    assert(get_le32(raw + 92) == 2u && get_le32(raw + 96) == 2u && get_le32(raw + 100) == 5u);

    /* Bit-exact round-trip read across both frames (studio present on frame 0, NULL on frame 1). */
    umber_capture loaded = {0};
    assert(umber_capture_read(path, &loaded, why, sizeof why) == 1);
    assert(loaded.frame_count == 2);
    assert(loaded.frames[0].material_count == 2 && loaded.frames[0].placement_count == 2 &&
           loaded.frames[0].studio != NULL);
    assert(material_eq_exact(&loaded.frames[0].materials[0], &mats[0]));
    assert(material_eq_exact(&loaded.frames[0].materials[1], &mats[1]));
    assert(placement_eq_exact(&loaded.frames[0].placements[0], &pls[0]));
    assert(placement_eq_exact(&loaded.frames[0].placements[1], &pls[1]));
    assert(studio_eq_exact(loaded.frames[0].studio, &studio));
    assert(loaded.frames[1].material_count == 0 && loaded.frames[1].placement_count == 0 &&
           loaded.frames[1].studio == NULL);

    /* Replay loaded v3 capture and verify UMBER_MATERIAL_FLAG_MITRED_CORNERS survives into packed GPU rows. */
    mock_backend *rb = calloc(1, sizeof *rb);
    assert(rb != NULL);
    rb->base.ops = &MOCK_OPS;
    rb->gpu_timed = true;
    rb->capture_materials = true;
    umber *rg = umber_open(&rb->base, loaded.faces, (int)loaded.face_count, why, sizeof why);
    umber_target *rt = umber_offscreen_target(&rb->base, loaded.width, loaded.height, why, sizeof why);
    assert(rg != NULL && rt != NULL);
    for (uint32_t ii = 0; ii < loaded.image_count; ii++) {
        assert(umber_image(rg, loaded.images[ii].ref, loaded.images[ii].width, loaded.images[ii].height,
                           loaded.images[ii].rgba) == 1);
    }
    umber_autopsy_options ropts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .no_primitives = true, .no_elements = true};
    umber_autopsy_report rrep = {0};
    assert(umber_autopsy_run(rg, rt, &loaded, &ropts, &rrep, why, sizeof why) == 1);
    umber_record rrec = {0};
    assert(umber_draw(rg, rt, &loaded.frames[0], &rrec) == 1 && umber_finish(rg, &rrec) == 1);
    assert(rb->captured_mat_count >= 2);
    assert((rb->captured_mats[0].meta[0] & UMBER_MATERIAL_FLAG_MITRED_CORNERS) != 0);
    assert((rb->captured_mats[1].meta[0] & UMBER_MATERIAL_FLAG_MITRED_CORNERS) == 0);
    umber_target_close(rt);
    umber_close(rg);
    umber_backend_close(&rb->base);
    umber_capture_free(&loaded);

    /* Negative v3 metadata mutations (checksum-valid). */
    uint8_t *mut = malloc((size_t)sz + 4);
    assert(mut != NULL);
    /* Bad meta_bytes (too small, too large). */
    memcpy(mut, raw, (size_t)sz);
    put_le32(mut + 48, 20u);
    write_rehashed_umbf(bad_path, mut, (size_t)sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && loaded.owned == NULL);
    memcpy(mut, raw, (size_t)sz);
    put_le32(mut + 48, 36u + 20u);
    write_rehashed_umbf(bad_path, mut, (size_t)sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && loaded.owned == NULL);
    /* Wrong material/placement/studio record byte lengths. */
    for (int off = 68; off <= 76; off += 4) {
        memcpy(mut, raw, (size_t)sz);
        put_le32(mut + off, get_le32(mut + off) + 8u);
        write_rehashed_umbf(bad_path, mut, (size_t)sz);
        assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "record sizes") != NULL);
    }
    /* Declaring 200-byte material records over a 196-byte payload fails material section sizing. */
    memcpy(mut, raw, (size_t)sz);
    put_le32(mut + 68, 200u);
    write_rehashed_umbf(bad_path, mut, (size_t)sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "material section") != NULL);
    /* Unsorted and duplicate ref_families (offsets 84, 88) and ref_images (offsets 96, 100). */
    memcpy(mut, raw, (size_t)sz);
    put_le32(mut + 84, 2u);
    put_le32(mut + 88, 0u);
    write_rehashed_umbf(bad_path, mut, (size_t)sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "ref_families") != NULL);
    memcpy(mut, raw, (size_t)sz);
    put_le32(mut + 84, 2u);
    put_le32(mut + 88, 2u);
    write_rehashed_umbf(bad_path, mut, (size_t)sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "ref_families") != NULL);
    memcpy(mut, raw, (size_t)sz);
    put_le32(mut + 96, 5u);
    put_le32(mut + 100, 2u);
    write_rehashed_umbf(bad_path, mut, (size_t)sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "ref_images") != NULL);
    memcpy(mut, raw, (size_t)sz);
    put_le32(mut + 96, 2u);
    put_le32(mut + 100, 2u);
    write_rehashed_umbf(bad_path, mut, (size_t)sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "ref_images") != NULL);
    /* Sorted/unique ref_families that don't match frames (change family 2 -> 3). */
    memcpy(mut, raw, (size_t)sz);
    put_le32(mut + 88, 3u);
    write_rehashed_umbf(bad_path, mut, (size_t)sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "resource IDs") != NULL);
    /* Truncated & trailing bytes on v3 capture. */
    memcpy(mut, raw, (size_t)sz - 8);
    write_rehashed_umbf(bad_path, mut, (size_t)sz - 8);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "checksum") == NULL);
    memcpy(mut, raw, (size_t)sz);
    mut[sz] = 0x5au;
    write_rehashed_umbf(bad_path, mut, (size_t)sz + 1);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "trailing") != NULL);
    free(mut);
    free(raw);

    /* Minimal v3 capture for per-frame material_section_bytes and invalid-index mutations. */
    umber_material m0 = umber_default_material();
    umber_material_placement p0 = umber_default_placement(0);
    umber_command mc = {.kind = UMBER_MATERIAL, .element = 1, .x = 4, .y = 4, .w = 32, .h = 32, .ref = 0};
    umber_frame mfr = {
        .commands = &mc,
        .count = 1,
        .materials = &m0,
        .material_count = 1,
        .placements = &p0,
        .placement_count = 1,
        .studio = &studio,
    };
    umber_capture mcap = {.width = 64, .height = 64, .frames = &mfr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &mcap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long msz = ftell(fp);
    assert(msz == 48 + 40 + 20 + 76 + 4 + 12 + 196 + 84 + 232);
    rewind(fp);
    uint8_t mbuf[712], mmut[712];
    assert(fread(mbuf, 1, sizeof mbuf, fp) == sizeof mbuf && fclose(fp) == 0);

    /* Mismatched material_section_bytes (offset 184), invalid has_studio=2 (offset 196), OOB placement.material (396),
     * OOB placement.backdrop (400), OOB placement.fallbacks (404), OOB cmd.ref (108 + 64 = 172). */
    memcpy(mmut, mbuf, sizeof mbuf);
    put_le32(mmut + 184, 520u);
    write_rehashed_umbf(bad_path, mmut, sizeof mmut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "material section") != NULL);

    memcpy(mmut, mbuf, sizeof mbuf);
    put_le32(mmut + 196, 2u);
    write_rehashed_umbf(bad_path, mmut, sizeof mmut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "material section") != NULL);

    memcpy(mmut, mbuf, sizeof mbuf);
    put_le32(mmut + 396, 5u);
    write_rehashed_umbf(bad_path, mmut, sizeof mmut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "placement") != NULL);

    memcpy(mmut, mbuf, sizeof mbuf);
    put_le32(mmut + 400, 9u);
    write_rehashed_umbf(bad_path, mmut, sizeof mmut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "placement") != NULL);

    memcpy(mmut, mbuf, sizeof mbuf);
    put_le32(mmut + 404, 2u);
    write_rehashed_umbf(bad_path, mmut, sizeof mmut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "placement") != NULL);

    memcpy(mmut, mbuf, sizeof mbuf);
    put_le32(mmut + 172, 1u);
    write_rehashed_umbf(bad_path, mmut, sizeof mmut);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "placement") != NULL);

    /* UMBER_MATERIAL inside v1 and v2 captures must be rejected on read. */
    umber_command fill_c = {.kind = UMBER_FILL, .w = 10, .h = 10};
    umber_frame fill_f = {.commands = &fill_c, .count = 1};
    umber_capture fill_cap = {.width = 64, .height = 64, .frames = &fill_f, .frame_count = 1};
    assert(umber_capture_write(bad_path, &fill_cap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL);
    uint8_t v1buf[48 + 20 + 76];
    assert(fread(v1buf, 1, sizeof v1buf, fp) == sizeof v1buf && fclose(fp) == 0);
    v1buf[68] = UMBER_MATERIAL;
    v1buf[69] = 0;
    write_rehashed_umbf(bad_path, v1buf, sizeof v1buf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0);
    put_le32(v1buf + 4, UMBER_CAPTURE_VERSION_V2);
    write_rehashed_umbf(bad_path, v1buf, sizeof v1buf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0);

    /* Writer rejects NULL material/placement pointers, NaN material fields, and bad studio light_count. */
    umber_frame bad_mfr = mfr;
    bad_mfr.materials = NULL;
    umber_capture bad_mcap = {.width = 64, .height = 64, .frames = &bad_mfr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &bad_mcap, why, sizeof why) == 0);
    bad_mfr = mfr;
    bad_mfr.placements = NULL;
    assert(umber_capture_write(bad_path, &bad_mcap, why, sizeof why) == 0);
    umber_material nan_mat = m0;
    nan_mat.bulge = NAN;
    bad_mfr = mfr;
    bad_mfr.materials = &nan_mat;
    assert(umber_capture_write(bad_path, &bad_mcap, why, sizeof why) == 0);
    umber_material bad_flag_mat = m0;
    bad_flag_mat.flags = 1u << 5;
    bad_mfr = mfr;
    bad_mfr.materials = &bad_flag_mat;
    assert(umber_capture_write(bad_path, &bad_mcap, why, sizeof why) == 0);
    umber_studio bad_st = studio;
    bad_st.light_count = UMBER_MAX_STUDIO_LIGHTS + 1;
    bad_mfr = mfr;
    bad_mfr.studio = &bad_st;
    assert(umber_capture_write(bad_path, &bad_mcap, why, sizeof why) == 0);

    /* 200-byte v3 material records when rim_softness > 0: exact round-trip, GPU packing, and validation. */
    umber_material smats[2] = {umber_default_material(), umber_default_material()};
    smats[0].transmission = 1.0f;
    smats[0].rim_band = 16.0f;
    smats[0].rim_softness = 24.5f;
    smats[1].transmission = 1.0f;
    smats[1].rim_band = 16.0f;
    smats[1].rim_softness = 0.0f;
    umber_material_placement spls[2] = {umber_default_placement(0), umber_default_placement(1)};
    umber_command scmds[2] = {
        {.kind = UMBER_MATERIAL, .element = 1, .x = 4, .y = 4, .w = 40, .h = 40, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 20, .y = 10, .w = 40, .h = 40, .ref = 1},
    };
    umber_frame sfr = {
        .commands = scmds,
        .count = 2,
        .materials = smats,
        .material_count = 2,
        .placements = spls,
        .placement_count = 2,
    };
    umber_capture scap = {.width = 64, .height = 64, .frames = &sfr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &scap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long ssz = ftell(fp);
    assert(ssz == 48 + 40 + 20 + 2 * 76 + 4 + 12 + 2 * 200 + 2 * 84);
    rewind(fp);
    uint8_t *sraw = malloc((size_t)ssz);
    assert(sraw != NULL && fread(sraw, 1, (size_t)ssz, fp) == (size_t)ssz && fclose(fp) == 0);
    assert(get_le32(sraw + 68) == 200u);
    free(sraw);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 1);
    assert(loaded.frames[0].material_count == 2);
    assert(material_eq_exact(&loaded.frames[0].materials[0], &smats[0]));
    assert(material_eq_exact(&loaded.frames[0].materials[1], &smats[1]));
    mock_backend *srb = calloc(1, sizeof *srb);
    assert(srb != NULL);
    srb->base.ops = &MOCK_OPS;
    srb->gpu_timed = true;
    srb->capture_materials = true;
    umber *srg = umber_open(&srb->base, NULL, 0, why, sizeof why);
    umber_target *srt = umber_offscreen_target(&srb->base, loaded.width, loaded.height, why, sizeof why);
    assert(srg != NULL && srt != NULL);
    umber_record srec = {0};
    assert(umber_draw(srg, srt, &loaded.frames[0], &srec) == 1 && umber_finish(srg, &srec) == 1);
    assert(srb->captured_mat_count >= 2);
    float packed_soft0 = 0.0f, packed_soft1 = 0.0f;
    memcpy(&packed_soft0, &srb->captured_mats[0].meta[1], sizeof packed_soft0);
    memcpy(&packed_soft1, &srb->captured_mats[1].meta[1], sizeof packed_soft1);
    assert(packed_soft0 == 24.5f && packed_soft1 == 0.0f);
    umber_target_close(srt);
    umber_close(srg);
    umber_backend_close(&srb->base);
    umber_capture_free(&loaded);

    /* Invalid rim_softness values rejected by writer validation. */
    const float bad_soft[3] = {-1.0f, NAN, 5000.0f};
    for (int bi = 0; bi < 3; bi++) {
        smats[0].rim_softness = bad_soft[bi];
        assert(umber_capture_write(bad_path, &scap, why, sizeof why) == 0);
    }

    puts("test_v3_capture_roundtrip_and_negative OK");
}

static void test_material_ablation_rewrite_and_turns(void) {
    char why[256] = "";
    mock_backend *m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &MOCK_OPS;
    m->gpu_timed = true;
    m->capture_materials = true;
    m->mock_material_bytes = 768u;
    umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&m->base, 256, 256, why, sizeof why);
    assert(g != NULL && t != NULL);

    umber_material mats[2];
    mats[0] = umber_default_material();
    mats[0].studio_gain = 1.2f;
    mats[0].ior = 1.52f;
    mats[0].bulge = 0.4f;
    mats[0].rim_light_width = 2.0f;
    mats[0].rim_light_colour[3] = 0.6f;
    mats[0].rim_light_colour2[3] = 0.4f;

    mats[1] = mats[0];
    mats[1].transmission = 0.9f;
    mats[1].frost = 6.0f;

    umber_material_placement pls[2] = {
        {
            .material = 0,
            .flags = UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE,
            .opacity = 1.0f,
            .rim_light_colour = {1.0f, 0.9f, 0.8f, 0.75f},
            .rim_light_colour2 = {0.5f, 0.6f, 1.0f, 0.5f},
            .rim_light_angle = 90.0f,
        },
        {
            .material = 1,
            .backdrop = 1,
            .fallbacks = 1,
            .flags = UMBER_MATERIAL_FLAG_TINT_OVERRIDE | UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE,
            .opacity = 1.0f,
            .tint = {0.9f, 0.95f, 1.0f, 0.25f},
            .rim_light_colour = {1.0f, 1.0f, 1.0f, 0.8f},
            .rim_light_colour2 = {0.7f, 0.8f, 1.0f, 0.45f},
            .rim_light_angle = 135.0f,
        },
    };
    umber_material mats_snap[2];
    umber_material_placement pls_snap[2];
    memcpy(mats_snap, mats, sizeof mats);
    memcpy(pls_snap, pls, sizeof pls);

    umber_command cmds[4] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 256, .h = 256, .colour = RGBA(20, 30, 50, 255)},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 10, .y = 10, .w = 60, .h = 60, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 3, .x = 80, .y = 10, .w = 60, .h = 60, .ref = 1},
        {.kind = UMBER_FILL, .element = 3, .x = 80, .y = 10, .w = 60, .h = 60, .colour = RGBA(40, 50, 70, 220)},
    };
    umber_frame fr = {
        .commands = cmds,
        .count = 4,
        .materials = mats,
        .material_count = 2,
        .placements = pls,
        .placement_count = 2,
    };
    umber_capture cap = {.width = 256, .height = 256, .frames = &fr, .frame_count = 1};

    /* 1. Invalid material_ablation bit rejected cleanly. */
    umber_autopsy_options opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .no_primitives = true, .no_elements = true};
    umber_autopsy_report rep = {0};
    opts.material_ablation = 1u << 4;
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 0 &&
           strstr(why, "material_ablation") != NULL);

    /* 2. Baseline captures original studio_gain/ior/bulge/rim_light + material_bytes. */
    opts.material_ablation = 0;
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 1);
    assert(rep.glass == UMBER_GLASS_FULL && rep.full.lenses == 1 && rep.full.lens_fallbacks == 0);
    assert(rep.full.material_bytes == 768u && rep.floor.material_bytes == 0u);
    assert(m->captured_mat_count == 2);
    assert(fabsf(m->captured_mats[0].grade[3] - 1.2f) < 1e-5f && fabsf(m->captured_mats[0].surface[3] - 1.52f) < 1e-5f);
    assert(fabsf(m->captured_mats[0].depth_rim[1] - 0.4f) < 1e-5f);
    assert(fabsf(m->captured_mats[0].depth_rim[2] - 2.0f) < 1e-5f &&
           fabsf(m->captured_mats[0].rim_light_colour[3] - 0.75f) < 1e-5f);
    umber_autopsy_free(&rep);

    /* 3. UMBER_ABLATE_NO_SPECULAR zeroes studio_gain and sets ior = 1.0 without mutating cap. */
    opts.material_ablation = UMBER_ABLATE_NO_SPECULAR;
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 1);
    assert(m->captured_mat_count == 2);
    for (uint32_t i = 0; i < m->captured_mat_count; i++) {
        assert(m->captured_mats[i].grade[3] == 0.0f && m->captured_mats[i].surface[3] == 1.0f);
        assert(fabsf(m->captured_mats[i].depth_rim[1] - 0.4f) < 1e-5f);
    }
    assert(memcmp(mats, mats_snap, sizeof mats) == 0 && memcmp(pls, pls_snap, sizeof pls) == 0);
    umber_autopsy_free(&rep);

    /* 4. UMBER_ABLATE_NO_DOME zeroes bulge without mutating cap. */
    opts.material_ablation = UMBER_ABLATE_NO_DOME;
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 1);
    assert(m->captured_mat_count == 2);
    for (uint32_t i = 0; i < m->captured_mat_count; i++) {
        assert(m->captured_mats[i].depth_rim[1] == 0.0f);
        assert(fabsf(m->captured_mats[i].grade[3] - 1.2f) < 1e-5f);
    }
    assert(memcmp(mats, mats_snap, sizeof mats) == 0 && memcmp(pls, pls_snap, sizeof pls) == 0);
    umber_autopsy_free(&rep);

    /* 5. UMBER_ABLATE_NO_RIM_LIGHT zeroes rim_light_width & material/placement rim alpha. */
    opts.material_ablation = UMBER_ABLATE_NO_RIM_LIGHT;
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 1);
    assert(m->captured_mat_count == 2);
    for (uint32_t i = 0; i < m->captured_mat_count; i++) {
        assert(m->captured_mats[i].depth_rim[2] == 0.0f);
        assert(m->captured_mats[i].rim_light_colour[3] == 0.0f && m->captured_mats[i].rim_light_colour2[3] == 0.0f);
    }
    assert(memcmp(mats, mats_snap, sizeof mats) == 0 && memcmp(pls, pls_snap, sizeof pls) == 0);
    umber_autopsy_free(&rep);

    /* 6. UMBER_ABLATE_FORCE_FALLBACK forces UMBER_GLASS_FALLBACK even when opts.glass == FULL. */
    opts.glass = UMBER_GLASS_FULL;
    opts.material_ablation = UMBER_ABLATE_FORCE_FALLBACK;
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 1);
    assert(rep.glass == UMBER_GLASS_FALLBACK && rep.full.lenses == 0 && rep.full.lens_fallbacks == 1);
    assert(memcmp(mats, mats_snap, sizeof mats) == 0 && memcmp(pls, pls_snap, sizeof pls) == 0);
    umber_autopsy_free(&rep);

    /* 7. Interleaved run with distinct material_ablation masks sharing cap leaves cap unmutated. */
    umber_autopsy_slot slots[2] = {
        {.core = g,
         .target = t,
         .options = {.rounds = 1,
                     .warmup = 0,
                     .warmup_disabled = true,
                     .no_primitives = true,
                     .no_elements = true,
                     .glass = UMBER_GLASS_FULL,
                     .material_ablation = UMBER_ABLATE_NO_SPECULAR | UMBER_ABLATE_NO_DOME}},
        {.core = g,
         .target = t,
         .options = {.rounds = 1,
                     .warmup = 0,
                     .warmup_disabled = true,
                     .no_primitives = true,
                     .no_elements = true,
                     .glass = UMBER_GLASS_FULL,
                     .material_ablation = UMBER_ABLATE_NO_RIM_LIGHT | UMBER_ABLATE_FORCE_FALLBACK}},
    };
    umber_autopsy_report ireps[2] = {0};
    assert(umber_autopsy_run_interleaved(slots, 2, &cap, ireps, why, sizeof why) == 1);
    assert(ireps[0].glass == UMBER_GLASS_FULL && ireps[0].full.lenses == 1);
    assert(ireps[1].glass == UMBER_GLASS_FALLBACK && ireps[1].full.lenses == 0 && ireps[1].full.lens_fallbacks == 1);
    assert(memcmp(mats, mats_snap, sizeof mats) == 0 && memcmp(pls, pls_snap, sizeof pls) == 0);
    umber_autopsy_free(&ireps[0]);
    umber_autopsy_free(&ireps[1]);

    /* 8. Opaque and transmissive materials follow the enclosing turn. Dropping a transmissive
     * material discards its fallback turn and preserves the enclosing turn on the trailing fill. */
    umber_command turn_mat_cmds[7] = {
        {.kind = UMBER_TURN, .element = 1, .x = 20, .y = 20, .w = 40, .h = 40, .p = {25.0f}, .ref = 1},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 20, .y = 20, .w = 40, .h = 40, .ref = 0},
        {.kind = UMBER_TURN, .element = 3, .x = 90, .y = 20, .w = 40, .h = 40, .p = {30.0f}, .ref = 3},
        {.kind = UMBER_MATERIAL, .element = 4, .x = 90, .y = 20, .w = 40, .h = 40, .ref = 1},
        {.kind = UMBER_TURN, .element = 4, .x = 90, .y = 20, .w = 40, .h = 40, .p = {-45.0f}, .ref = 1},
        {.kind = UMBER_FILL, .element = 5, .x = 90, .y = 20, .w = 40, .h = 40, .colour = RGBA(220, 60, 40, 255)},
        {.kind = UMBER_SHADOW,
         .element = 99,
         .x = 0,
         .y = 0,
         .w = 8,
         .h = 8,
         .colour = RGBA(0, 0, 0, 255),
         .p = {2.0f}},
    };
    umber_frame tmfr = {
        .commands = turn_mat_cmds,
        .count = 7,
        .materials = mats,
        .material_count = 2,
        .placements = pls,
        .placement_count = 2,
    };
    umber_capture tmcap = {.width = 256, .height = 256, .frames = &tmfr, .frame_count = 1};
    uint32_t drop99 = 99;
    umber_autopsy_options topts = {
        .rounds = 1,
        .warmup = 0,
        .warmup_disabled = true,
        .no_primitives = true,
        .no_elements = true,
        .glass = UMBER_GLASS_FULL,
        .filter = {.without_elements = &drop99, .without_element_count = 1},
    };
    assert(umber_autopsy_run(g, t, &tmcap, &topts, &rep, why, sizeof why) == 1);
    assert(m->saw_material_turned && !m->saw_material_unturned && m->saw_material_glass);
    assert(m->saw_fill_turned && fabsf(m->last_fill_sin - sinf(30.0f * 3.14159265f / 180.0f)) < 1e-4f);
    umber_autopsy_free(&rep);

    /* Ablating UMBER_MATERIAL drops fallback -45 deg turn so FILL keeps outer +30 deg turn. */
    topts.filter = (umber_autopsy_filter){.without_kinds = 1u << UMBER_MATERIAL};
    assert(umber_autopsy_run(g, t, &tmcap, &topts, &rep, why, sizeof why) == 1);
    assert(!m->saw_material_turned && !m->saw_material_unturned);
    assert(m->saw_fill_turned && fabsf(m->last_fill_sin - sinf(30.0f * 3.14159265f / 180.0f)) < 1e-4f);
    umber_autopsy_free(&rep);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);
    puts("test_material_ablation_rewrite_and_turns OK");
}

static void test_material_filter_scope_and_rim_cardinality(void) {
    char why[256] = "";
    mock_backend *m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &MOCK_OPS;
    m->gpu_timed = true;
    m->capture_materials = true;
    umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&m->base, 128, 128, why, sizeof why);
    assert(g != NULL && t != NULL);

    umber_autopsy_options opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .no_primitives = true, .no_elements = true};

    /* 1. Dropping a parent UMBER_MATERIAL does not cascade through nested fallback spans. */
    umber_material mats[3] = {umber_default_material(), umber_default_material(), umber_default_material()};
    mats[0].rim_light_width = 2.0f;
    mats[0].bulge = 0.4f;
    mats[0].studio_gain = 1.2f;
    mats[1].transmission = 0.8f;
    mats[1].frost = 4.0f;
    mats[2].transmission = 0.85f;
    mats[2].frost = 6.0f;
    umber_material_placement pls[3] = {umber_default_placement(0), umber_default_placement(1),
                                       umber_default_placement(2)};
    pls[0].fallbacks = 1;
    pls[1].fallbacks = 1;
    umber_lens lens = {.opacity = 1.0f, .fallbacks = 1};
    umber_command nest_cmds[3] = {
        {.kind = UMBER_MATERIAL, .element = 10, .x = 4, .y = 4, .w = 20, .h = 20, .ref = 0},
        {.kind = UMBER_LENS, .element = 20, .x = 4, .y = 4, .w = 20, .h = 20, .ref = 0},
        {.kind = UMBER_FILL, .element = 30, .x = 32, .y = 4, .w = 20, .h = 20, .colour = RGBA(10, 20, 30, 255)},
    };
    umber_frame nest_fr = {
        .commands = nest_cmds,
        .count = 3,
        .lenses = &lens,
        .lens_count = 1,
        .materials = mats,
        .material_count = 3,
        .placements = pls,
        .placement_count = 3,
    };
    umber_capture nest_cap = {.width = 128, .height = 128, .frames = &nest_fr, .frame_count = 1};
    uint32_t drop10 = 10;
    for (int nested = 0; nested < 2; nested++) {
        nest_cmds[1].kind = nested == 0 ? UMBER_LENS : UMBER_MATERIAL;
        nest_cmds[1].ref = nested == 0 ? 0u : 1u;
        umber_autopsy_options full_opts = {
            .rounds = 1, .warmup = 0, .warmup_disabled = true, .no_primitives = false, .no_elements = false};
        umber_autopsy_report full = {0};
        assert(umber_autopsy_run(g, t, &nest_cap, &full_opts, &full, why, sizeof why) == 1);
        assert(full.full.kind_instances[UMBER_STAT_FILL] == 1);
        bool saw_mat = false;
        for (uint32_t i = 0; i < full.primitive_count; i++) {
            if (full.primitives[i].kind == UMBER_MATERIAL) {
                saw_mat = true;
                assert(full.primitives[i].commands_removed == (nested == 0 ? 2u : 3u));
            }
        }
        assert(saw_mat);
        umber_autopsy_free(&full);

        umber_autopsy_options trim = full_opts;
        trim.filter = (umber_autopsy_filter){.without_elements = &drop10, .without_element_count = 1};
        umber_autopsy_report flt = {0};
        assert(umber_autopsy_run(g, t, &nest_cap, &trim, &flt, why, sizeof why) == 1);
        assert(flt.full.commands == 1 && flt.full.kind_instances[UMBER_STAT_FILL] == 1);
        assert(flt.full.kind_instances[UMBER_STAT_MATERIAL] == 0 && flt.full.lenses == 0);
        assert(flt.primitive_count == 1 && flt.primitives[0].kind == UMBER_FILL);
        assert(flt.element_count == 1 && flt.elements[0].element == 30);
        umber_autopsy_free(&flt);
    }

    /* 1b. Independently selected nested material expands its own fallback span, unlike parent-only removal. */
    umber_material_placement ind_pls[2] = {umber_default_placement(1), umber_default_placement(0)};
    ind_pls[0].fallbacks = 1;
    ind_pls[1].fallbacks = 1;
    umber_command ind_cmds[3] = {
        {.kind = UMBER_MATERIAL, .element = 10, .x = 4, .y = 4, .w = 20, .h = 20, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 20, .x = 28, .y = 4, .w = 20, .h = 20, .ref = 1},
        {.kind = UMBER_FILL, .element = 30, .x = 56, .y = 4, .w = 20, .h = 20, .colour = RGBA(10, 20, 30, 255)},
    };
    umber_frame ind_fr = {
        .commands = ind_cmds,
        .count = 3,
        .materials = mats,
        .material_count = 3,
        .placements = ind_pls,
        .placement_count = 2,
    };
    umber_capture ind_cap = {.width = 128, .height = 128, .frames = &ind_fr, .frame_count = 1};
    umber_autopsy_options ind_opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .glass = UMBER_GLASS_FALLBACK, .all_elements = true};
    umber_autopsy_report ind_base = {0};
    assert(umber_autopsy_run(g, t, &ind_cap, &ind_opts, &ind_base, why, sizeof why) == 1);
    assert(ind_base.full.kind_instances[UMBER_STAT_MATERIAL] == 1 &&
           ind_base.full.kind_instances[UMBER_STAT_FILL] == 0);
    bool ind_saw_mat = false;
    for (uint32_t i = 0; i < ind_base.primitive_count; i++) {
        if (ind_base.primitives[i].kind == UMBER_MATERIAL) {
            ind_saw_mat = true;
            assert(ind_base.primitives[i].commands_removed == 3);
        }
    }
    assert(ind_saw_mat);
    umber_autopsy_free(&ind_base);

    uint32_t drop_both[2] = {10, 20};
    umber_autopsy_options ind_parent = ind_opts;
    ind_parent.filter = (umber_autopsy_filter){.without_elements = drop_both, .without_element_count = 1};
    umber_autopsy_report ind_r = {0};
    assert(umber_autopsy_run(g, t, &ind_cap, &ind_parent, &ind_r, why, sizeof why) == 1);
    assert(ind_r.full.commands == 1 && ind_r.full.kind_instances[UMBER_STAT_FILL] == 1 &&
           ind_r.full.kind_instances[UMBER_STAT_MATERIAL] == 0);
    umber_autopsy_free(&ind_r);

    umber_autopsy_options ind_both = ind_opts;
    ind_both.filter = (umber_autopsy_filter){.without_elements = drop_both, .without_element_count = 2};
    assert(umber_autopsy_run(g, t, &ind_cap, &ind_both, &ind_r, why, sizeof why) == 1);
    assert(ind_r.full.commands == 0 && ind_r.full.kind_instances[UMBER_STAT_FILL] == 0 &&
           ind_r.full.kind_instances[UMBER_STAT_MATERIAL] == 0);
    umber_autopsy_free(&ind_r);

    umber_autopsy_options ind_prim = ind_opts;
    ind_prim.filter = (umber_autopsy_filter){.without_kinds = 1u << UMBER_MATERIAL};
    assert(umber_autopsy_run(g, t, &ind_cap, &ind_prim, &ind_r, why, sizeof why) == 1);
    assert(ind_r.full.commands == 0 && ind_r.full.kind_instances[UMBER_STAT_FILL] == 0 &&
           ind_r.full.kind_instances[UMBER_STAT_MATERIAL] == 0);
    umber_autopsy_free(&ind_r);

    /* 2. Filtering all scoped fallback commands preserves scoped fallback (no intrinsic fallback). */
    umber_material_placement sf_pls[2] = {umber_default_placement(1), umber_default_placement(0)};
    sf_pls[0].fallbacks = 1;
    umber_command sf_cmds[3] = {
        {.kind = UMBER_MATERIAL, .element = 10, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
        {.kind = UMBER_FILL, .element = 20, .x = 4, .y = 4, .w = 24, .h = 24, .colour = RGBA(40, 50, 60, 255)},
        {.kind = UMBER_MATERIAL, .element = 30, .x = 40, .y = 4, .w = 24, .h = 24, .ref = 1},
    };
    umber_frame sf_fr = {
        .commands = sf_cmds,
        .count = 3,
        .materials = mats,
        .material_count = 3,
        .placements = sf_pls,
        .placement_count = 2,
    };
    umber_capture sf_cap = {.width = 128, .height = 128, .frames = &sf_fr, .frame_count = 1};
    umber_autopsy_filter sf_filters[2] = {
        {.only_kinds = 1u << UMBER_MATERIAL},
        {.without_kinds = 1u << UMBER_FILL},
    };
    for (int fi = 0; fi < 2; fi++) {
        umber_autopsy_options ro = {
            .rounds = 1, .warmup = 0, .warmup_disabled = true, .no_primitives = false, .all_elements = true};
        ro.filter = sf_filters[fi];
        ro.glass = UMBER_GLASS_FULL;
        umber_autopsy_report rfull = {0};
        assert(umber_autopsy_run(g, t, &sf_cap, &ro, &rfull, why, sizeof why) == 1);
        assert(rfull.full.commands == 2);
        assert(rfull.full.kind_instances[UMBER_STAT_MATERIAL] == 2 && rfull.full.kind_instances[UMBER_STAT_FILL] == 0);
        assert(rfull.full.lenses == 1 && rfull.full.lens_fallbacks == 0);
        assert(rfull.primitive_count == 1 && rfull.primitives[0].kind == UMBER_MATERIAL);
        assert(rfull.primitives[0].commands_removed == 2);
        assert(rfull.element_count == 2);
        for (uint32_t i = 0; i < rfull.element_count; i++) {
            assert((rfull.elements[i].element == 10 || rfull.elements[i].element == 30) &&
                   rfull.elements[i].commands == 1);
        }
        umber_autopsy_free(&rfull);

        ro.material_ablation = UMBER_ABLATE_FORCE_FALLBACK;
        umber_autopsy_report rfb = {0};
        assert(umber_autopsy_run(g, t, &sf_cap, &ro, &rfb, why, sizeof why) == 1);
        assert(rfb.glass == UMBER_GLASS_FALLBACK && rfb.full.commands == 2);
        assert(rfb.full.kind_instances[UMBER_STAT_MATERIAL] == 1 && rfb.full.kind_instances[UMBER_STAT_FILL] == 0);
        assert(rfb.full.lenses == 0 && rfb.full.lens_fallbacks == 1);
        assert(rfb.element_count == 2);
        for (uint32_t i = 0; i < rfb.element_count; i++) {
            assert((rfb.elements[i].element == 10 || rfb.elements[i].element == 30) && rfb.elements[i].commands == 1);
        }
        umber_autopsy_free(&rfb);

        /* Single transmissive material with scoped fallback removed draws zero materials/fills. */
        sf_fr.count = 2;
        umber_autopsy_options rsingle = opts;
        rsingle.filter = sf_filters[fi];
        rsingle.glass = UMBER_GLASS_FALLBACK;
        umber_autopsy_report rs = {0};
        assert(umber_autopsy_run(g, t, &sf_cap, &rsingle, &rs, why, sizeof why) == 1);
        assert(rs.full.commands == 1);
        assert(rs.full.kind_instances[UMBER_STAT_MATERIAL] == 0 && rs.full.kind_instances[UMBER_STAT_FILL] == 0);
        assert(rs.full.lenses == 0 && rs.full.lens_fallbacks == 1);
        umber_autopsy_free(&rs);
        sf_fr.count = 3;
    }

    /* 3. Nested transmissive material inside an outer transmissive material's fallback span. */
    umber_material_placement nf_pls[3] = {umber_default_placement(1), umber_default_placement(2),
                                          umber_default_placement(0)};
    nf_pls[0].fallbacks = 2;
    nf_pls[1].fallbacks = 1;
    umber_command nf_cmds[4] = {
        {.kind = UMBER_MATERIAL, .element = 10, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 11, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 1},
        {.kind = UMBER_FILL, .element = 12, .x = 4, .y = 4, .w = 24, .h = 24, .colour = RGBA(40, 50, 60, 255)},
        {.kind = UMBER_MATERIAL, .element = 13, .x = 40, .y = 4, .w = 24, .h = 24, .ref = 2},
    };
    umber_frame nf_fr = {
        .commands = nf_cmds,
        .count = 4,
        .materials = mats,
        .material_count = 3,
        .placements = nf_pls,
        .placement_count = 3,
    };
    umber_capture nf_cap = {.width = 128, .height = 128, .frames = &nf_fr, .frame_count = 1};
    umber_autopsy_options nf_opts = opts;
    nf_opts.filter = (umber_autopsy_filter){.only_kinds = 1u << UMBER_MATERIAL};
    nf_opts.glass = UMBER_GLASS_FULL;
    umber_autopsy_report nrf = {0};
    assert(umber_autopsy_run(g, t, &nf_cap, &nf_opts, &nrf, why, sizeof why) == 1);
    assert(nrf.full.kind_instances[UMBER_STAT_MATERIAL] == 2 && nrf.full.kind_instances[UMBER_STAT_FILL] == 0);
    assert(nrf.full.lenses == 1 && nrf.full.lens_fallbacks == 0);
    umber_autopsy_free(&nrf);

    nf_opts.glass = UMBER_GLASS_FALLBACK;
    assert(umber_autopsy_run(g, t, &nf_cap, &nf_opts, &nrf, why, sizeof why) == 1);
    assert(nrf.full.kind_instances[UMBER_STAT_MATERIAL] == 1 && nrf.full.kind_instances[UMBER_STAT_FILL] == 0);
    assert(nrf.full.lenses == 0 && nrf.full.lens_fallbacks == 2);
    umber_autopsy_free(&nrf);

    /* 4. An empty fallback span preserves the enclosing turn on the glass and trailing fill. */
    umber_command tf_cmds[4] = {
        {.kind = UMBER_TURN, .element = 1, .x = 40, .y = 40, .w = 40, .h = 40, .p = {30.0f}, .ref = 3},
        {.kind = UMBER_MATERIAL, .element = 10, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
        {.kind = UMBER_FILL, .element = 20, .x = 4, .y = 4, .w = 24, .h = 24, .colour = RGBA(40, 50, 60, 255)},
        {.kind = UMBER_FILL, .element = 30, .x = 40, .y = 40, .w = 24, .h = 24, .colour = RGBA(90, 20, 30, 255)},
    };
    umber_frame tf_fr = {
        .commands = tf_cmds,
        .count = 4,
        .materials = mats,
        .material_count = 3,
        .placements = sf_pls,
        .placement_count = 2,
    };
    umber_capture tf_cap = {.width = 128, .height = 128, .frames = &tf_fr, .frame_count = 1};
    uint32_t drop20 = 20;
    umber_autopsy_options tf_opts = opts;
    tf_opts.filter = (umber_autopsy_filter){.without_elements = &drop20, .without_element_count = 1};
    tf_opts.glass = UMBER_GLASS_FULL;
    umber_autopsy_report tr = {0};
    assert(umber_autopsy_run(g, t, &tf_cap, &tf_opts, &tr, why, sizeof why) == 1);
    assert(tr.full.kind_instances[UMBER_STAT_MATERIAL] == 1 && tr.full.kind_instances[UMBER_STAT_FILL] == 1);
    assert(m->saw_material_glass && m->saw_material_turned && !m->saw_material_unturned && m->saw_fill_turned);
    assert(fabsf(m->last_fill_sin - sinf(30.0f * 3.14159265f / 180.0f)) < 1e-4f);
    umber_autopsy_free(&tr);

    tf_opts.material_ablation = UMBER_ABLATE_FORCE_FALLBACK;
    assert(umber_autopsy_run(g, t, &tf_cap, &tf_opts, &tr, why, sizeof why) == 1);
    assert(tr.full.kind_instances[UMBER_STAT_MATERIAL] == 0 && tr.full.kind_instances[UMBER_STAT_FILL] == 1);
    assert(m->saw_fill_turned && fabsf(m->last_fill_sin - sinf(30.0f * 3.14159265f / 180.0f)) < 1e-4f);
    umber_autopsy_free(&tr);

    /* 5. NO_RIM_LIGHT keeps RIM_LIGHT_OVERRIDE so shared-base placements emit unchanged GPU rows. */
    umber_material_placement rim_pls[2] = {umber_default_placement(0), umber_default_placement(0)};
    rim_pls[0].flags = UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE;
    rim_pls[1].flags = UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE;
    rim_pls[0].rim_light_colour[3] = 0.5f;
    rim_pls[0].rim_light_colour2[3] = 0.6f;
    rim_pls[0].rim_light_angle = 40.0f;
    rim_pls[1].rim_light_colour[3] = 0.7f;
    rim_pls[1].rim_light_colour2[3] = 0.8f;
    rim_pls[1].rim_light_angle = 80.0f;
    umber_material mats_before[3];
    umber_material_placement rim_pls_before[2];
    memcpy(mats_before, mats, sizeof mats);
    memcpy(rim_pls_before, rim_pls, sizeof rim_pls);
    umber_command rim_cmds[2] = {
        {.kind = UMBER_MATERIAL, .element = 10, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 20, .x = 40, .y = 4, .w = 24, .h = 24, .ref = 1},
    };
    umber_frame rim_fr = {
        .commands = rim_cmds,
        .count = 2,
        .materials = mats,
        .material_count = 3,
        .placements = rim_pls,
        .placement_count = 2,
    };
    umber_capture rim_cap = {.width = 128, .height = 128, .frames = &rim_fr, .frame_count = 1};
    umber_autopsy_report rbase = {0}, rnorim = {0};
    umber_autopsy_options ro_base = opts, ro_norim = opts;
    ro_norim.material_ablation = UMBER_ABLATE_NO_RIM_LIGHT;
    assert(umber_autopsy_run(g, t, &rim_cap, &ro_base, &rbase, why, sizeof why) == 1);
    assert(m->captured_mat_count == 2);
    assert(fabsf(m->captured_mats[0].depth_rim[3] - 40.0f) < 1e-4f &&
           fabsf(m->captured_mats[1].depth_rim[3] - 80.0f) < 1e-4f);
    assert(m->captured_mats[0].depth_rim[2] > 0.0f && m->captured_mats[0].rim_light_colour[3] > 0.0f);
    umber_autopsy_free(&rbase);

    assert(umber_autopsy_run(g, t, &rim_cap, &ro_norim, &rnorim, why, sizeof why) == 1);
    assert(m->captured_mat_count == 2);
    assert(fabsf(m->captured_mats[0].depth_rim[3] - 40.0f) < 1e-4f &&
           fabsf(m->captured_mats[1].depth_rim[3] - 80.0f) < 1e-4f);
    for (uint32_t i = 0; i < 2; i++) {
        assert(m->captured_mats[i].depth_rim[2] == 0.0f);
        assert(m->captured_mats[i].rim_light_colour[3] == 0.0f && m->captured_mats[i].rim_light_colour2[3] == 0.0f);
    }
    umber_autopsy_free(&rnorim);

    umber_autopsy_slot islots[2] = {
        {.core = g, .target = t, .options = ro_base},
        {.core = g, .target = t, .options = ro_norim},
    };
    umber_autopsy_report ireps[2] = {0};
    assert(umber_autopsy_run_interleaved(islots, 2, &rim_cap, ireps, why, sizeof why) == 1);
    assert(ireps[0].full.kind_instances[UMBER_STAT_MATERIAL] == 2 &&
           ireps[1].full.kind_instances[UMBER_STAT_MATERIAL] == 2);
    assert(m->captured_mat_count == 2);
    assert(memcmp(mats, mats_before, sizeof mats) == 0 && memcmp(rim_pls, rim_pls_before, sizeof rim_pls) == 0);
    umber_autopsy_free(&ireps[0]);
    umber_autopsy_free(&ireps[1]);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);
    puts("test_material_filter_scope_and_rim_cardinality OK");
}

static void assert_element_row(const umber_autopsy_report *r, uint32_t element, uint32_t expected_cmds) {
    for (uint32_t i = 0; i < r->element_count; i++) {
        if (r->elements[i].element == element) {
            assert(r->elements[i].commands == expected_cmds);
            return;
        }
    }
    assert(!"expected element row missing from report");
}

static void test_material_sentinel_element_limit(void) {
    char why[256] = "";
    mock_backend *m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &MOCK_OPS;
    m->gpu_timed = true;
    umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&m->base, 400, 220, why, sizeof why);
    assert(g != NULL && t != NULL);

    umber_material mat = umber_default_material();
    mat.transmission = 0.8f;
    umber_material_placement pl = umber_default_placement(0);
    pl.fallbacks = 1;
    umber_command cmds[UMBER_MAX_ELEMENTS + 1];
    cmds[0] = (umber_command){.kind = UMBER_MATERIAL, .element = 1, .x = 4, .y = 4, .w = 8, .h = 8};
    for (uint32_t i = 1; i <= UMBER_MAX_ELEMENTS; i++) {
        cmds[i] = (umber_command){
            .kind = UMBER_FILL,
            .element = i == 1 ? 900u : i,
            .x = (float)((i % 32u) * 12u),
            .y = (float)((i / 32u) * 12u),
            .w = 8,
            .h = 8,
            .colour = RGBA(50, 70, 90, 255),
        };
    }
    umber_frame fr = {
        .commands = cmds,
        .count = UMBER_MAX_ELEMENTS + 1,
        .materials = &mat,
        .material_count = 1,
        .placements = &pl,
        .placement_count = 1,
    };
    umber_capture cap = {.width = 400, .height = 220, .frames = &fr, .frame_count = 1};
    uint32_t drop = 900;
    for (int mode = 0; mode < 3; mode++) {
        umber_autopsy_options opts = {
            .rounds = 1,
            .warmup = 0,
            .warmup_disabled = true,
            .no_primitives = true,
            .top_elements = UMBER_MAX_ELEMENTS,
            .glass = mode == 0 ? UMBER_GLASS_FALLBACK : UMBER_GLASS_FULL,
            .material_ablation = mode == 1 ? UMBER_ABLATE_FORCE_FALLBACK : 0u,
            .filter = {.without_elements = &drop, .without_element_count = 1},
        };
        umber_autopsy_report r = {0};
        assert(umber_autopsy_run(g, t, &cap, &opts, &r, why, sizeof why) == 1);
        assert(!r.elements_truncated);
        assert(r.element_count == UMBER_MAX_ELEMENTS);
        assert(r.full.commands == UMBER_MAX_ELEMENTS);
        assert(r.full.kind_instances[UMBER_STAT_FILL] == UMBER_MAX_ELEMENTS - 1);
        assert_element_row(&r, 1, 1);
        assert_element_row(&r, UMBER_MAX_ELEMENTS, 1);
        umber_autopsy_free(&r);
    }

    /* Lens-row overflow: >UMBER_MAX_LENS_ROWS transmissive materials with sentinels under fallback. */
    enum { OVER_MATS = UMBER_MAX_LENS_ROWS + 4 };
    umber_material_placement over_pls[OVER_MATS];
    umber_command over_cmds[OVER_MATS * 2];
    for (uint32_t i = 0; i < OVER_MATS; i++) {
        over_pls[i] = umber_default_placement(0);
        over_pls[i].fallbacks = 1;
        over_cmds[i * 2] =
            (umber_command){.kind = UMBER_MATERIAL, .element = i + 1, .x = 4, .y = 4, .w = 8, .h = 8, .ref = i};
        over_cmds[i * 2 + 1] = (umber_command){
            .kind = UMBER_FILL, .element = 900, .x = 4, .y = 4, .w = 8, .h = 8, .colour = RGBA(10, 20, 30, 255)};
    }
    umber_frame over_fr = {
        .commands = over_cmds,
        .count = OVER_MATS * 2,
        .materials = &mat,
        .material_count = 1,
        .placements = over_pls,
        .placement_count = OVER_MATS,
    };
    umber_capture over_cap = {.width = 400, .height = 220, .frames = &over_fr, .frame_count = 1};
    umber_autopsy_options over_opts = {
        .rounds = 1,
        .warmup = 0,
        .warmup_disabled = true,
        .no_primitives = true,
        .top_elements = OVER_MATS,
        .glass = UMBER_GLASS_FALLBACK,
        .filter = {.without_elements = &drop, .without_element_count = 1},
    };
    umber_autopsy_report over_r = {0};
    assert(umber_autopsy_run(g, t, &over_cap, &over_opts, &over_r, why, sizeof why) == 1);
    assert(!over_r.elements_truncated && over_r.element_count == OVER_MATS);
    assert(over_r.full.commands == OVER_MATS);
    assert_element_row(&over_r, 1, 1);
    assert_element_row(&over_r, OVER_MATS, 1);
    umber_autopsy_free(&over_r);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);
    puts("test_material_sentinel_element_limit OK");
}

static void test_material_sentinel_lens_row_overflow(void) {
    char why[256] = "";
    mock_backend *m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &MOCK_OPS;
    m->gpu_timed = true;
    umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&m->base, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL);

    umber_material mat = umber_default_material();
    mat.transmission = 0.8f;
    umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(0)};
    pls[0].fallbacks = 1;
    umber_lens zero_lens = {0};
    enum { PREFIX = UMBER_MAX_LENS_ROWS };
    umber_command cmds[PREFIX + 3];
    memset(cmds, 0, sizeof cmds);
    for (uint32_t i = 0; i < PREFIX; i++) {
        cmds[i] = (umber_command){.kind = UMBER_LENS, .element = 101, .x = 4, .y = 4, .w = 8, .h = 8};
    }
    cmds[PREFIX] =
        (umber_command){.kind = UMBER_MATERIAL, .element = 201, .x = 4, .y = 4, .w = 4200, .h = 4200, .clip = 1};
    cmds[PREFIX + 1] = (umber_command){.kind = UMBER_FILL, .element = 900, .x = 8, .y = 8, .w = 8, .h = 8};
    cmds[PREFIX + 2] =
        (umber_command){.kind = UMBER_MATERIAL, .element = 202, .x = 20, .y = 20, .w = 8, .h = 8, .ref = 1};
    int32_t clip[4] = {0, 0, 64, 64};
    umber_frame fr = {
        .commands = cmds,
        .count = PREFIX + 3,
        .lenses = &zero_lens,
        .lens_count = 1,
        .clips = clip,
        .clip_count = 1,
        .materials = &mat,
        .material_count = 1,
        .placements = pls,
        .placement_count = 2,
    };
    umber_capture cap = {.width = 64, .height = 64, .frames = &fr, .frame_count = 1};
    uint32_t drop = 900;
    umber_autopsy_options opts = {
        .rounds = 1,
        .warmup = 0,
        .warmup_disabled = true,
        .no_primitives = true,
        .all_elements = true,
        .glass = UMBER_GLASS_FULL,
        .filter = {.without_elements = &drop, .without_element_count = 1},
    };

    /* 1. 128 UNSEEN prefix rows + PAST_BUDGET material (sentinel executes) + later fitting transmissive material. */
    umber_autopsy_report r = {0};
    assert(umber_autopsy_run(g, t, &cap, &opts, &r, why, sizeof why) == 1);
    assert(!r.elements_truncated);
    assert(r.full.lenses == 1 && r.full.lens_fallbacks == 1);
    assert(r.full.commands == PREFIX + 2);
    assert_element_row(&r, 101, PREFIX);
    assert_element_row(&r, 201, 1);
    assert_element_row(&r, 202, 1);
    umber_autopsy_free(&r);

    /* 2. 128 UNSEEN prefix rows + clipped transmissive material on no_lenses backend (NO_BACKDROPS fallback). */
    cmds[PREFIX].x = 100;
    cmds[PREFIX].w = 8;
    cmds[PREFIX].h = 8;
    m->base.no_lenses = true;
    assert(umber_autopsy_run(g, t, &cap, &opts, &r, why, sizeof why) == 1);
    assert(!r.elements_truncated);
    assert(r.full.lenses == 0 && r.full.lens_fallbacks == 2);
    assert(r.full.commands == PREFIX + 2);
    assert_element_row(&r, 201, 1);
    assert_element_row(&r, 202, 1);
    umber_autopsy_free(&r);

    /* 3. Same clipped material with backdrops enabled skips its sentinel and still reports commands == 1. */
    m->base.no_lenses = false;
    assert(umber_autopsy_run(g, t, &cap, &opts, &r, why, sizeof why) == 1);
    assert(!r.elements_truncated);
    assert(r.full.lenses == 1 && r.full.lens_fallbacks == 0);
    assert_element_row(&r, 201, 1);
    assert_element_row(&r, 202, 1);
    umber_autopsy_free(&r);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);
    puts("test_material_sentinel_lens_row_overflow OK");
}

static int replan_probe_mock_frame(umber_backend *b, umber_target *t, const umber_plan *plan, umber_record *rec) {
    mock_backend *m = (mock_backend *)b;
    if (m->replan_once && rec->commands == m->replan_on_cmd_count && m->replan_triggers == 0) {
        m->replan_triggers++;
        b->no_lenses = true;
        return UMBER_FRAME_REPLAN;
    }
    int res = mock_frame(b, t, plan, rec);
    if (m->replan_flap && res == UMBER_FRAME_DRAWN && (m->watch_target == NULL || t == m->watch_target)) {
        m->replan_triggers++;
        b->no_lenses = !b->no_lenses;
    }
    return res;
}

static void test_material_sentinel_probe_replan_and_overflow(void) {
    char why[256] = "";
    umber_backend_ops ops = MOCK_OPS;
    ops.frame = replan_probe_mock_frame;
    umber_material mat = umber_default_material();
    mat.transmission = 0.8f;
    umber_material_placement pl = umber_default_placement(0);
    pl.fallbacks = 1;
    uint32_t drop = 900;
    umber_command cmds[3] = {
        {.kind = UMBER_MATERIAL, .element = 201, .x = 5, .y = 5, .w = 8, .h = 8, .ref = 0},
        {.kind = UMBER_FILL, .element = 900, .x = 5, .y = 5, .w = 8, .h = 8, .colour = RGBA(50, 120, 30, 255)},
        {.kind = UMBER_FILL, .element = 202, .x = 5, .y = 5, .w = 8, .h = 8, .colour = RGBA(50, 120, 30, 255)},
    };
    umber_frame fr = {
        .commands = cmds,
        .count = 3,
        .materials = &mat,
        .material_count = 1,
        .placements = &pl,
        .placement_count = 1,
    };
    umber_capture cap = {.width = 64, .height = 64, .frames = &fr, .frame_count = 1};
    umber_autopsy_options opts = {
        .rounds = 1,
        .warmup = 0,
        .warmup_disabled = true,
        .glass = UMBER_GLASS_FULL,
        .no_primitives = true,
        .all_elements = true,
        .filter = {.without_elements = &drop, .without_element_count = 1},
    };

    /* 1. One-time UMBER_FRAME_REPLAN switching no_lenses between base and dup retries cleanly. */
    mock_backend *m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &ops;
    m->gpu_timed = true;
    m->replan_once = true;
    m->replan_on_cmd_count = 4;
    umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&m->base, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_autopsy_report r = {0};
    assert(umber_autopsy_run(g, t, &cap, &opts, &r, why, sizeof why) == 1);
    assert(m->replan_triggers == 1 && m->base.no_lenses);
    assert(!r.elements_truncated && r.full.commands == 2);
    assert_element_row(&r, 201, 1);
    assert_element_row(&r, 202, 1);
    umber_autopsy_free(&r);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);

    /* 2. Persistently flapping backend rejects cleanly with zeroed report and no leaks. */
    m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &ops;
    m->gpu_timed = true;
    m->replan_flap = true;
    g = umber_open(&m->base, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(&m->base, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL);
    m->watch_target = t;
    memset(&r, 0, sizeof r);
    why[0] = '\0';
    assert(umber_autopsy_run(g, t, &cap, &opts, &r, why, sizeof why) == 0);
    assert(m->replan_triggers == 6);
    assert(strstr(why, "probe sentinel frame 0") != NULL);
    assert(strstr(why, "changed plan between draws") != NULL);
    assert(r.elements == NULL && r.primitives == NULL && r.element_count == 0 && r.primitive_count == 0 &&
           r.full.commands == 0);
    umber_autopsy_free(&r);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);

    /* 3. Overflow IDs remain captured and exclude tag 513 when the recovered frame overflows. */
    umber_command ov_cmds[UMBER_MAX_ELEMENTS + 2];
    ov_cmds[0] = (umber_command){.kind = UMBER_MATERIAL, .element = 1, .x = 5, .y = 5, .w = 8, .h = 8, .ref = 0};
    ov_cmds[1] = (umber_command){
        .kind = UMBER_FILL, .element = 900, .x = 5, .y = 5, .w = 8, .h = 8, .colour = RGBA(50, 120, 30, 255)};
    for (uint32_t i = 2; i < UMBER_MAX_ELEMENTS + 2; i++) {
        ov_cmds[i] = (umber_command){
            .kind = UMBER_FILL, .element = i, .x = 5, .y = 5, .w = 8, .h = 8, .colour = RGBA(50, 120, 30, 255)};
    }
    umber_frame ov_frames[2] = {
        {.commands = ov_cmds,
         .count = UMBER_MAX_ELEMENTS + 2,
         .materials = &mat,
         .material_count = 1,
         .placements = &pl,
         .placement_count = 1},
        {.commands = &ov_cmds[UMBER_MAX_ELEMENTS + 1], .count = 1},
    };
    umber_capture ov_cap = {.width = 64, .height = 64, .frames = ov_frames, .frame_count = 2};
    umber_autopsy_options ov_opts = opts;
    ov_opts.all_elements = false;
    ov_opts.top_elements = UMBER_MAX_ELEMENTS;
    m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &ops;
    m->gpu_timed = true;
    m->replan_once = true;
    m->replan_on_cmd_count = UMBER_MAX_ELEMENTS + 3;
    g = umber_open(&m->base, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(&m->base, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL);
    m->watch_target = t;
    memset(&r, 0, sizeof r);
    assert(umber_autopsy_run(g, t, &ov_cap, &ov_opts, &r, why, sizeof why) == 1);
    assert(m->replan_triggers == 1 && m->base.no_lenses);
    assert(r.elements_truncated && r.element_count == UMBER_MAX_ELEMENTS);
    assert_element_row(&r, 1, 1);
    for (uint32_t i = 0; i < r.element_count; i++) {
        assert(r.elements[i].element != UMBER_MAX_ELEMENTS + 1);
    }
    umber_autopsy_free(&r);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);
    puts("test_material_sentinel_probe_replan_and_overflow OK");
}

static char *replace_all_substr(const char *src, const char *needle, const char *repl) {
    size_t nlen = strlen(needle), rlen = strlen(repl), slen = strlen(src);
    size_t count = 0;
    for (const char *p = src; (p = strstr(p, needle)) != NULL; p += nlen) {
        count++;
    }
    assert(count > 0);
    size_t out_cap = slen + count * (rlen > nlen ? rlen - nlen : 0) + 1;
    char *out = malloc(out_cap);
    assert(out != NULL);
    const char *cur = src;
    char *dst = out;
    const char *hit = NULL;
    while ((hit = strstr(cur, needle)) != NULL) {
        size_t chunk = (size_t)(hit - cur);
        memcpy(dst, cur, chunk);
        dst += chunk;
        memcpy(dst, repl, rlen);
        dst += rlen;
        cur = hit + nlen;
    }
    strcpy(dst, cur);
    return out;
}

static void test_material_bytes_json_and_vulkan(const char *font_path) {
    char why[512] = "";
    umber_vulkan_options vopts = {.frames_in_flight = 2, .validation = true, .cpu = true, .cpu_lenses = true};
    umber_backend *b = umber_vulkan_open(&vopts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 200, 140, why, sizeof why);
    assert(g != NULL && t != NULL);

    umber_material mats[2];
    mats[0] = umber_default_material();
    mats[0].metallic = 0.7f;
    mats[0].bulge = 0.35f;
    mats[0].studio_gain = 1.1f;
    mats[0].rim_light_width = 2.0f;
    mats[0].rim_light_colour[3] = 0.5f;
    mats[1] = mats[0];
    mats[1].transmission = 0.9f;
    mats[1].frost = 8.0f;
    mats[1].refraction = 6.0f;
    mats[1].rim_band = 12.0f;

    umber_material_placement pls[2] = {
        umber_default_placement(0),
        umber_default_placement(1),
    };
    pls[1].backdrop = 2;
    pls[1].fallbacks = 1;
    pls[1].flags = UMBER_MATERIAL_FLAG_TINT_OVERRIDE | UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE;
    pls[1].tint[3] = 0.25f;
    pls[1].rim_light_colour[3] = 0.6f;

    umber_studio studio = umber_default_studio();
    umber_command cmds[4] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 200, .h = 140, .colour = RGBA(24, 34, 58, 255)},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 12, .y = 12, .w = 72, .h = 48, .radii = {8, 8, 8, 8}, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 3, .x = 96, .y = 12, .w = 88, .h = 64, .radii = {10, 10, 10, 10}, .ref = 1},
        {.kind = UMBER_FILL, .element = 3, .x = 96, .y = 12, .w = 88, .h = 64, .colour = RGBA(40, 52, 74, 220)},
    };
    umber_capture_name names[3] = {{1, "bg"}, {2, "mat-opaque"}, {3, "mat-glass"}};
    umber_material mats_seq[3][2];
    umber_frame frs[3];
    for (int f = 0; f < 3; f++) {
        mats_seq[f][0] = mats[0];
        mats_seq[f][1] = mats[1];
        mats_seq[f][0].metallic = 0.7f + 0.02f * (float)f;
        mats_seq[f][1].metallic = 0.7f + 0.02f * (float)f;
        frs[f] = (umber_frame){
            .commands = cmds,
            .count = 4,
            .clear = RGBA(10, 14, 22, 255),
            .materials = mats_seq[f],
            .material_count = 2,
            .placements = pls,
            .placement_count = 2,
            .studio = &studio,
        };
    }
    umber_face face = {.path = font_path, .weight = 400};
    umber_capture cap = {
        .width = 200,
        .height = 140,
        .faces = &face,
        .face_count = 1,
        .names = names,
        .name_count = 3,
        .frames = frs,
        .frame_count = 3,
    };

    /* 1. Full Vulkan autopsy: UMBER_MATERIAL primitive/element ablation + material_bytes accounting. */
    umber_autopsy_options opts = {.rounds = 2, .warmup = 1, .glass = UMBER_GLASS_FULL, .profile_name = "vk13/full"};
    umber_autopsy_report rep = {0};
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 1);
    assert(rep.full.material_bytes > 0 && rep.full.bytes_uploaded >= rep.full.material_bytes);
    assert(rep.floor.material_bytes == 0);
    assert(rep.full.kind_instances[UMBER_STAT_MATERIAL] == 2);
    assert(rep.full.lenses == 1 && rep.full.lens_fallbacks == 0);
    bool saw_mat_prim = false, saw_mat_elem = false;
    for (uint32_t i = 0; i < rep.primitive_count; i++) {
        if (rep.primitives[i].kind == UMBER_MATERIAL) {
            saw_mat_prim = true;
            assert(rep.primitives[i].commands_removed == 3); /* 2 UMBER_MATERIAL + 1 scoped fallback */
            assert(rep.primitives[i].instances == 2 && rep.primitives[i].pass_breaks_delta == 1);
        }
    }
    for (uint32_t i = 0; i < rep.element_count; i++) {
        if (rep.elements[i].element == 3) {
            saw_mat_elem = true;
            assert(strcmp(rep.elements[i].name, "mat-glass") == 0 && rep.elements[i].pass_breaks_delta == 1);
        }
    }
    assert(saw_mat_prim && saw_mat_elem);

    /* 2. JSON round-trip of material_bytes + pre-L2b legacy JSON without material_bytes + bad JSON rejection. */
    size_t jlen = umber_autopsy_json(&rep, NULL, 0);
    char *jbuf = malloc(jlen + 1);
    assert(jbuf != NULL && umber_autopsy_json(&rep, jbuf, jlen + 1) == jlen);
    assert(strstr(jbuf, "\"material_bytes\":") != NULL);
    umber_autopsy_report parsed = {0};
    assert(umber_autopsy_parse_json(jbuf, jlen, &parsed, why, sizeof why) == 1);
    assert(parsed.full.material_bytes == rep.full.material_bytes && parsed.floor.material_bytes == 0);
    umber_autopsy_free(&parsed);

    char needle[64];
    snprintf(needle, sizeof needle, ",\"material_bytes\":%llu", (unsigned long long)rep.full.material_bytes);
    char *legacy = replace_all_substr(jbuf, needle, "");
    char *legacy2 = replace_all_substr(legacy, ",\"material_bytes\":0", "");
    assert(umber_autopsy_parse_json(legacy2, strlen(legacy2), &parsed, why, sizeof why) == 1);
    assert(parsed.full.material_bytes == 0 && parsed.floor.material_bytes == 0);
    umber_autopsy_free(&parsed);
    free(legacy);
    free(legacy2);

    const char *bad_mb[] = {
        ",\"material_bytes\":-1",
        ",\"material_bytes\":1.5",
        ",\"material_bytes\":\"64\"",
        ",\"material_bytes\":null",
        ",\"material_bytes\":1,\"material_bytes\":2",
    };
    for (size_t i = 0; i < sizeof bad_mb / sizeof *bad_mb; i++) {
        char *mut = replace_all_substr(jbuf, needle, bad_mb[i]);
        umber_autopsy_report bad = {0};
        assert(umber_autopsy_parse_json(mut, strlen(mut), &bad, why, sizeof why) == 0);
        free(mut);
    }
    free(jbuf);

    /* 3. --without prim=material and --only prim=material filtering + diff with UMBER_MATERIAL primitive rows. */
    umber_autopsy_options flt_opts = {
        .rounds = 1,
        .warmup = 0,
        .warmup_disabled = true,
        .no_elements = true,
        .filter = {.without_kinds = 1u << UMBER_MATERIAL},
    };
    umber_autopsy_report rep_nomat = {0};
    assert(umber_autopsy_run(g, t, &cap, &flt_opts, &rep_nomat, why, sizeof why) == 1);
    assert(rep_nomat.full.commands == 1 && rep_nomat.full.kind_instances[UMBER_STAT_MATERIAL] == 0);
    assert(rep_nomat.full.material_bytes == 0);

    umber_autopsy_diff_report diff = {0};
    assert(umber_autopsy_diff(&rep, &rep_nomat, &diff, why, sizeof why) == 1);
    bool saw_mat_diff = false;
    for (uint32_t i = 0; i < diff.primitive_count; i++) {
        if (diff.primitives[i].kind == UMBER_MATERIAL) {
            saw_mat_diff = true;
            assert(diff.primitives[i].in_base && !diff.primitives[i].in_candidate);
        }
    }
    assert(saw_mat_diff);
    umber_autopsy_diff_free(&diff);
    umber_autopsy_free(&rep_nomat);

    flt_opts.filter = (umber_autopsy_filter){.only_kinds = 1u << UMBER_MATERIAL};
    umber_autopsy_report rep_only = {0};
    assert(umber_autopsy_run(g, t, &cap, &flt_opts, &rep_only, why, sizeof why) == 1);
    assert(rep_only.full.kind_instances[UMBER_STAT_MATERIAL] == 2 &&
           rep_only.full.kind_instances[UMBER_STAT_FILL] == 0);
    assert(rep_only.full.material_bytes > 0);
    umber_autopsy_free(&rep_only);

    /* 4. Live Vulkan run with all 4 per-term material ablation flags combined (zero validation errors). */
    umber_autopsy_options ab_opts = {
        .rounds = 1,
        .warmup = 0,
        .warmup_disabled = true,
        .no_primitives = true,
        .no_elements = true,
        .glass = UMBER_GLASS_FULL,
        .material_ablation =
            UMBER_ABLATE_NO_SPECULAR | UMBER_ABLATE_NO_DOME | UMBER_ABLATE_NO_RIM_LIGHT | UMBER_ABLATE_FORCE_FALLBACK,
    };
    umber_autopsy_report rep_ab = {0};
    assert(umber_autopsy_run(g, t, &cap, &ab_opts, &rep_ab, why, sizeof why) == 1);
    assert(rep_ab.glass == UMBER_GLASS_FALLBACK && rep_ab.full.lenses == 0 && rep_ab.full.lens_fallbacks == 1);
    umber_autopsy_free(&rep_ab);
    umber_autopsy_free(&rep);

    /* 5. Vulkan NO_RIM_LIGHT keeps material_bytes identical for shared-base rim-override placements. */
    umber_material_placement rim_pls[2] = {umber_default_placement(0), umber_default_placement(0)};
    rim_pls[0].flags = UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE;
    rim_pls[1].flags = UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE;
    rim_pls[0].rim_light_colour[3] = 0.5f;
    rim_pls[0].rim_light_colour2[3] = 0.6f;
    rim_pls[0].rim_light_angle = 40.0f;
    rim_pls[1].rim_light_colour[3] = 0.7f;
    rim_pls[1].rim_light_colour2[3] = 0.8f;
    rim_pls[1].rim_light_angle = 80.0f;
    umber_command rim_cmds[2] = {
        {.kind = UMBER_MATERIAL, .element = 10, .x = 12, .y = 12, .w = 64, .h = 48, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 20, .x = 96, .y = 12, .w = 64, .h = 48, .ref = 1},
    };
    umber_frame rim_frs[3];
    for (int f = 0; f < 3; f++) {
        rim_frs[f] = (umber_frame){
            .commands = rim_cmds,
            .count = 2,
            .clear = RGBA(10, 14, 22, 255),
            .materials = mats_seq[f],
            .material_count = 2,
            .placements = rim_pls,
            .placement_count = 2,
            .studio = &studio,
        };
    }
    umber_capture rim_cap = {.width = 200, .height = 140, .frames = rim_frs, .frame_count = 3};
    umber_autopsy_options vk_base_opts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .no_primitives = true, .no_elements = true};
    umber_autopsy_options vk_norim_opts = vk_base_opts;
    vk_norim_opts.material_ablation = UMBER_ABLATE_NO_RIM_LIGHT;
    umber_autopsy_report vk_base = {0}, vk_norim = {0};
    assert(umber_autopsy_run(g, t, &rim_cap, &vk_base_opts, &vk_base, why, sizeof why) == 1);
    assert(umber_autopsy_run(g, t, &rim_cap, &vk_norim_opts, &vk_norim, why, sizeof why) == 1);
    assert(vk_base.full.kind_instances[UMBER_STAT_MATERIAL] == 2 &&
           vk_norim.full.kind_instances[UMBER_STAT_MATERIAL] == 2);
    assert(vk_base.full.material_bytes > 0 && vk_norim.full.material_bytes == vk_base.full.material_bytes);
    umber_autopsy_free(&vk_base);
    umber_autopsy_free(&vk_norim);

    /* 6. Vulkan forced-fallback capacity test: synthetic sentinel preserves all 512 element slots. */
    umber_material lim_mat = umber_default_material();
    lim_mat.transmission = 0.8f;
    umber_material_placement lim_pl = umber_default_placement(0);
    lim_pl.fallbacks = 1;
    umber_command lim_cmds[UMBER_MAX_ELEMENTS + 1];
    lim_cmds[0] = (umber_command){.kind = UMBER_MATERIAL, .element = 1, .x = 4, .y = 4, .w = 8, .h = 8};
    for (uint32_t i = 1; i <= UMBER_MAX_ELEMENTS; i++) {
        lim_cmds[i] = (umber_command){
            .kind = UMBER_FILL,
            .element = i == 1 ? 900u : i,
            .x = (float)((i % 32u) * 12u),
            .y = (float)((i / 32u) * 12u),
            .w = 8,
            .h = 8,
            .colour = RGBA(50, 70, 90, 255),
        };
    }
    umber_frame lim_fr = {
        .commands = lim_cmds,
        .count = UMBER_MAX_ELEMENTS + 1,
        .clear = RGBA(10, 14, 22, 255),
        .materials = &lim_mat,
        .material_count = 1,
        .placements = &lim_pl,
        .placement_count = 1,
    };
    umber_capture lim_cap = {.width = 400, .height = 220, .frames = &lim_fr, .frame_count = 1};
    uint32_t lim_drop = 900;
    umber_autopsy_options lim_opts = {
        .rounds = 1,
        .warmup = 0,
        .warmup_disabled = true,
        .no_primitives = true,
        .top_elements = UMBER_MAX_ELEMENTS,
        .material_ablation = UMBER_ABLATE_FORCE_FALLBACK,
        .filter = {.without_elements = &lim_drop, .without_element_count = 1},
    };
    umber_autopsy_report vk_lim = {0};
    assert(umber_autopsy_run(g, t, &lim_cap, &lim_opts, &vk_lim, why, sizeof why) == 1);
    assert(!vk_lim.elements_truncated && vk_lim.element_count == UMBER_MAX_ELEMENTS);
    assert(vk_lim.full.commands == UMBER_MAX_ELEMENTS);
    assert(vk_lim.full.kind_instances[UMBER_STAT_FILL] == UMBER_MAX_ELEMENTS - 1);
    assert_element_row(&vk_lim, 1, 1);
    assert_element_row(&vk_lim, UMBER_MAX_ELEMENTS, 1);
    umber_autopsy_free(&vk_lim);

    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    puts("test_material_bytes_json_and_vulkan OK");
}

static void test_optimizer_ablation_and_pixel_parity(const char *font_path) {
    char why[512] = "";
    uint32_t mask = 99u;
    assert(umber_autopsy_parse_optimizer("all", &mask) == 1 && mask == 0u);
    assert(umber_autopsy_parse_optimizer("none", &mask) == 1 &&
           mask ==
               (UMBER_OPT_NO_BATCH | UMBER_OPT_NO_OCCLUSION | UMBER_OPT_NO_COALESCE | UMBER_OPT_NO_MATERIAL_COMPACT));
    assert(umber_autopsy_parse_optimizer("no-batch", &mask) == 1 && mask == UMBER_OPT_NO_BATCH);
    assert(umber_autopsy_parse_optimizer("no-occlusion", &mask) == 1 && mask == UMBER_OPT_NO_OCCLUSION);
    assert(umber_autopsy_parse_optimizer("no-coalesce", &mask) == 1 && mask == UMBER_OPT_NO_COALESCE);
    assert(umber_autopsy_parse_optimizer("no-material-compact", &mask) == 1 && mask == UMBER_OPT_NO_MATERIAL_COMPACT);
    assert(umber_autopsy_parse_optimizer("no-batch+no-coalesce", &mask) == 1 &&
           mask == (UMBER_OPT_NO_BATCH | UMBER_OPT_NO_COALESCE));
    assert(umber_autopsy_parse_optimizer("", &mask) == 0);
    assert(umber_autopsy_parse_optimizer("bogus", &mask) == 0);
    assert(umber_autopsy_parse_optimizer("all+no-batch", &mask) == 0);
    assert(umber_autopsy_parse_optimizer("no-batch+", &mask) == 0);
    assert(umber_autopsy_parse_optimizer("+no-batch", &mask) == 0);

    umber_vulkan_options vopts = {.frames_in_flight = 2, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&vopts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 200, 140, why, sizeof why);
    assert(g != NULL && t != NULL);

    uint8_t img_px[16 * 16 * 4];
    for (int i = 0; i < 16 * 16; i++) {
        img_px[i * 4 + 0] = (uint8_t)((i * 7) & 255);
        img_px[i * 4 + 1] = (uint8_t)((i * 13) & 255);
        img_px[i * 4 + 2] = 180;
        img_px[i * 4 + 3] = 255;
    }
    umber_capture_image img = {.ref = 1, .width = 16, .height = 16, .rgba = img_px};
    umber_face face = {.path = font_path, .weight = 400, .family = 0};

    umber_material mats[2] = {umber_default_material(), umber_default_material()};
    memcpy(mats[0].base_colour, (float[4]){0.25f, 0.45f, 0.70f, 1.0f}, sizeof mats[0].base_colour);
    memcpy(mats[1].base_colour, (float[4]){0.75f, 0.35f, 0.25f, 1.0f}, sizeof mats[1].base_colour);
    umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(1)};

    umber_command cmds[32];
    memset(cmds, 0, sizeof cmds);
    uint32_t n = 0;
    /* 0: Background gradient partially occluded by opaque fill below. */
    cmds[n++] = (umber_command){.kind = UMBER_GRADIENT,
                                .element = 1,
                                .x = 0,
                                .y = 0,
                                .w = 200,
                                .h = 140,
                                .colour = RGBA(24, 34, 58, 255),
                                .colour2 = RGBA(62, 40, 82, 255),
                                .p = {90.0f}};
    /* 1: Opaque material 0 completely occluded by fill 2 -> tests material compaction. */
    cmds[n++] = (umber_command){.kind = UMBER_MATERIAL, .element = 2, .x = 12, .y = 12, .w = 40, .h = 28, .ref = 0};
    /* 2: Opaque fill occluding gradient and material 0 -> tests occlusion splitting/culling. */
    cmds[n++] = (umber_command){
        .kind = UMBER_FILL, .element = 3, .x = 8, .y = 8, .w = 56, .h = 40, .colour = RGBA(40, 56, 84, 255)};
    /* 3: Visible opaque material 1. */
    cmds[n++] = (umber_command){.kind = UMBER_MATERIAL, .element = 4, .x = 72, .y = 8, .w = 44, .h = 32, .ref = 1};
    /* 4..15: Disjoint alternating mixed pipelines -> tests cross-pipeline batching. */
    for (uint32_t k = 0; k < 12; k++) {
        float x = 8.0f + (float)(k % 6u) * 30.0f;
        float y = 56.0f + (float)(k / 6u) * 24.0f;
        if (k % 3 == 0) {
            cmds[n++] = (umber_command){.kind = UMBER_FILL,
                                        .element = 10u + k,
                                        .x = x,
                                        .y = y,
                                        .w = 22,
                                        .h = 16,
                                        .colour = RGBA(80, 120, 200, 220)};
        } else if (k % 3 == 1) {
            cmds[n++] = (umber_command){.kind = UMBER_ARC,
                                        .element = 10u + k,
                                        .x = x,
                                        .y = y,
                                        .w = 18,
                                        .h = 18,
                                        .colour = RGBA(90, 210, 150, 255),
                                        .p = {3.0f, 0.0f, 0.75f}};
        } else {
            cmds[n++] = (umber_command){.kind = UMBER_IMAGE,
                                        .element = 10u + k,
                                        .x = x,
                                        .y = y,
                                        .w = 16,
                                        .h = 16,
                                        .colour = RGBA(255, 255, 255, 255),
                                        .ref = 1};
        }
    }
    /* Two disjoint lenses with a non-overlapping intervening draw -> tests backdrop coalescing. */
    uint32_t bd0 = n;
    cmds[n++] = (umber_command){
        .kind = UMBER_FILL, .element = 30, .x = 132, .y = 10, .w = 56, .h = 24, .colour = RGBA(140, 100, 60, 255)};
    uint32_t bd1 = n;
    umber_lens lenses[2] = {
        {.deviation = 4.0f,
         .reach = 4.0f,
         .band = 8.0f,
         .scatter = 1.0f,
         .opacity = 1.0f,
         .tint = {1.0f, 1.0f, 1.0f, 0.2f},
         .backdrop = bd0,
         .fallbacks = 0},
        {.deviation = 4.0f,
         .reach = 4.0f,
         .band = 8.0f,
         .scatter = 1.0f,
         .opacity = 1.0f,
         .tint = {1.0f, 1.0f, 1.0f, 0.2f},
         .backdrop = bd1,
         .fallbacks = 0},
    };
    cmds[n++] = (umber_command){
        .kind = UMBER_LENS, .element = 31, .x = 10, .y = 104, .w = 72, .h = 28, .radii = {8, 8, 8, 8}, .ref = 0};
    cmds[n++] = (umber_command){
        .kind = UMBER_LENS, .element = 32, .x = 110, .y = 104, .w = 72, .h = 28, .radii = {8, 8, 8, 8}, .ref = 1};

    umber_material opt_mats_seq[3][2];
    umber_frame opt_frs[3];
    for (int f = 0; f < 3; f++) {
        opt_mats_seq[f][0] = mats[0];
        opt_mats_seq[f][1] = mats[1];
        opt_mats_seq[f][0].base_colour[0] = 0.25f + 0.05f * (float)f;
        opt_mats_seq[f][1].base_colour[0] = 0.75f - 0.05f * (float)f;
        opt_frs[f] = (umber_frame){
            .commands = cmds,
            .count = n,
            .lenses = lenses,
            .lens_count = 2,
            .clear = RGBA(12, 16, 24, 255),
            .materials = opt_mats_seq[f],
            .material_count = 2,
            .placements = pls,
            .placement_count = 2,
        };
    }
    umber_capture cap = {
        .width = 200,
        .height = 140,
        .faces = &face,
        .face_count = 1,
        .images = &img,
        .image_count = 1,
        .frames = opt_frs,
        .frame_count = 3,
    };

    /* Unknown optimizer_disable bit must be rejected cleanly. */
    umber_autopsy_report bad = {0};
    umber_autopsy_options bad_opts = {.rounds = 1, .warmup = 0, .warmup_disabled = true, .optimizer_disable = 1u << 4};
    assert(umber_autopsy_run(g, t, &cap, &bad_opts, &bad, why, sizeof why) == 0 &&
           strstr(why, "optimizer_disable") != NULL);
    assert(umber_autopsy_verify_optimizer_pixels(g, t, &cap, &bad_opts, why, sizeof why) == 0 &&
           strstr(why, "optimizer_disable") != NULL);

    /* Full-optimization baseline. */
    umber_autopsy_options base_opts = {
        .rounds = 2,
        .warmup = 1,
        .no_elements = true,
        .no_primitives = true,
        .glass = UMBER_GLASS_FULL,
    };
    umber_autopsy_report rep_base = {0};
    assert(umber_autopsy_run(g, t, &cap, &base_opts, &rep_base, why, sizeof why) == 1);
    assert(rep_base.optimizer_disable == 0u && !rep_base.optimizer_pixels_verified);
    assert(rep_base.full.cpu_spans[UMBER_SPAN_BATCH].p50_ns > 0.0);

    /* Independently disable each optimizer pass + all combined, verifying bit-for-bit pixel match. */
    static const uint32_t MASKS[5] = {
        UMBER_OPT_NO_BATCH,
        UMBER_OPT_NO_OCCLUSION,
        UMBER_OPT_NO_COALESCE,
        UMBER_OPT_NO_MATERIAL_COMPACT,
        UMBER_OPT_NO_BATCH | UMBER_OPT_NO_OCCLUSION | UMBER_OPT_NO_COALESCE | UMBER_OPT_NO_MATERIAL_COMPACT,
    };
    umber_optimizer(g, UMBER_OPT_NO_BATCH);
    for (size_t mi = 0; mi < 5; mi++) {
        umber_autopsy_options opts = base_opts;
        opts.optimizer_disable = MASKS[mi];
        opts.verify_optimizer_pixels = true;
        umber_autopsy_report rep = {0};
        assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 1);
        assert(rep.optimizer_disable == MASKS[mi] && rep.optimizer_pixels_verified);
        /* Caller's optimizer mask must be restored on exit. */
        assert(umber_optimizer_disabled(g) == UMBER_OPT_NO_BATCH);
        if (MASKS[mi] == UMBER_OPT_NO_BATCH) {
            assert(rep.full.draws > rep_base.full.draws);
        } else if (MASKS[mi] == UMBER_OPT_NO_OCCLUSION) {
            assert(rep.full.total_pixels > rep_base.full.total_pixels);
        } else if (MASKS[mi] == UMBER_OPT_NO_COALESCE) {
            assert(rep.full.pass_breaks > rep_base.full.pass_breaks);
        } else if (MASKS[mi] == UMBER_OPT_NO_MATERIAL_COMPACT) {
            assert(rep.full.material_bytes > rep_base.full.material_bytes);
        }
        /* JSON round-trip preserves optimizer_disable and optimizer_pixels_verified. */
        size_t jlen = umber_autopsy_json(&rep, NULL, 0);
        char *jbuf = malloc(jlen + 1);
        assert(jbuf != NULL && umber_autopsy_json(&rep, jbuf, jlen + 1) == jlen);
        umber_autopsy_report parsed = {0};
        assert(umber_autopsy_parse_json(jbuf, jlen, &parsed, why, sizeof why) == 1);
        assert(parsed.optimizer_disable == MASKS[mi] && parsed.optimizer_pixels_verified);
        umber_autopsy_free(&parsed);
        if (mi == 0) {
            char *pos = strstr(jbuf, "\"optimizer_disable\":1");
            assert(pos != NULL);
            char *bad_json = malloc(jlen + 4);
            assert(bad_json != NULL);
            size_t pref = (size_t)(pos - jbuf) + strlen("\"optimizer_disable\":");
            memcpy(bad_json, jbuf, pref);
            memcpy(bad_json + pref, "99", 2);
            memcpy(bad_json + pref + 2, jbuf + pref + 1, jlen - pref);
            assert(umber_autopsy_parse_json(bad_json, strlen(bad_json), &parsed, why, sizeof why) == 0);
            free(bad_json);
        }
        free(jbuf);
        umber_autopsy_free(&rep);
    }
    umber_optimizer(g, 0u);

    /* Direct pixel-verification helper succeeds and preserves caller mask. */
    umber_autopsy_options ver_opts = {.glass = UMBER_GLASS_FULL, .optimizer_disable = MASKS[4]};
    assert(umber_autopsy_verify_optimizer_pixels(g, t, &cap, &ver_opts, why, sizeof why) == 1);
    assert(umber_optimizer_disabled(g) == 0u);

    umber_autopsy_free(&rep_base);
    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    puts("test_optimizer_ablation_and_pixel_parity OK");
}

static void test_p2b_compact_capture_replay_parity(const char *font_path, const char *scratch) {
    char why[512] = "";
    const int W = 192, H = 128;
    umber_vulkan_options opts = {.frames_in_flight = 2, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face face = {.path = font_path, .weight = 400, .family = 0};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);

    umber_material mat = umber_default_material();
    mat.base_colour[0] = 0.25f;
    mat.base_colour[1] = 0.55f;
    mat.base_colour[2] = 0.85f;
    umber_material_placement pl = umber_default_placement(0);
    enum { NRECT = 24, NTEXT = 8 };
    umber_command cmds[NRECT + NTEXT + 1];
    char texts[NTEXT][32];
    uint32_t n = 0;
    for (int i = 0; i < NRECT; i++) {
        cmds[n++] = (umber_command){.kind = UMBER_FILL,
                                    .element = (uint32_t)(1 + i),
                                    .x = (float)((i % 6) * 30 + 6),
                                    .y = (float)((i / 6) * 28 + 6),
                                    .w = 26,
                                    .h = 24,
                                    .colour = RGBA(36 + i * 7, 50 + i * 5, 80 + i * 3, i < 16 ? 255 : 180)};
    }
    for (int i = 0; i < NTEXT; i++) {
        snprintf(texts[i], sizeof texts[i], "autopsy-row-%02d: OK", i);
        cmds[n++] = (umber_command){.kind = UMBER_TEXT,
                                    .element = (uint32_t)(100 + i),
                                    .x = 8.0f,
                                    .y = (float)(8 + i * 14),
                                    .w = 176.0f,
                                    .h = 14.0f,
                                    .colour = RGBA(235, 240, 250, 255),
                                    .p = {11.0f, 400.0f, 0, 0},
                                    .ref = 0,
                                    .length = (uint32_t)strlen(texts[i]),
                                    .text = texts[i]};
    }
    cmds[n++] = (umber_command){
        .kind = UMBER_MATERIAL, .element = 200, .x = 132, .y = 84, .w = 50, .h = 34, .radii = {8, 8, 8, 8}, .ref = 0};
    umber_frame fr = {
        .commands = cmds,
        .count = n,
        .clear = RGBA(12, 16, 22, 255),
        .materials = &mat,
        .material_count = 1,
        .placements = &pl,
        .placement_count = 1,
    };

    size_t bytes = (size_t)W * (size_t)H * 4u;
    uint8_t *live_px = calloc(bytes, 1);
    uint8_t *replay_px = calloc(bytes, 1);
    umber_record *rec_live = calloc(1, sizeof *rec_live);
    umber_record *rec_rep = calloc(1, sizeof *rec_rep);
    assert(live_px && replay_px && rec_live && rec_rep);

    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec_live) && umber_finish(g, rec_live) && umber_target_read(t, live_px, bytes));
    assert(rec_live->instances > 100);
    /* Compact packing keeps instance upload well below half of canonical 160B/instance. */
    assert(rec_live->instance_bytes < (uint64_t)rec_live->instances * 80u);

    char path[512];
    snprintf(path, sizeof path, "%s/p2b-compact.umbf", scratch);
    umber_capture src = {
        .width = W,
        .height = H,
        .faces = &face,
        .face_count = 1,
        .frames = &fr,
        .frame_count = 1,
    };
    assert(umber_capture_write(path, &src, why, sizeof why) == 1);
    umber_capture loaded = {0};
    assert(umber_capture_read(path, &loaded, why, sizeof why) == 1);
    assert(loaded.frame_count == 1 && loaded.frames[0].count == n);

    umber_target_capture(t);
    assert(umber_draw(g, t, &loaded.frames[0], rec_rep) && umber_finish(g, rec_rep) &&
           umber_target_read(t, replay_px, bytes));
    assert(rec_rep->instances == rec_live->instances);
    assert(memcmp(live_px, replay_px, bytes) == 0);

    umber_autopsy_report rep = {0};
    umber_autopsy_options aopts = {.warmup = 1, .rounds = 2, .glass = UMBER_GLASS_FULL};
    assert(umber_autopsy_run(g, t, &loaded, &aopts, &rep, why, sizeof why) == 1);
    assert(rep.full.instances == rec_live->instances);
    umber_autopsy_free(&rep);
    umber_capture_free(&loaded);

    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);

    umber_forget_record(g, rec_live);
    umber_forget_record(g, rec_rep);
    free(rec_live);
    free(rec_rep);
    free(live_px);
    free(replay_px);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    puts("test_p2b_compact_capture_replay_parity OK");
}

static void test_v4_capture_screen_space_and_parity(const char *font_path, const char *dir) {
    char path[512], bad_path[512], why[512] = "";
    snprintf(path, sizeof path, "%s/v4_roundtrip.umbf", dir);
    snprintf(bad_path, sizeof bad_path, "%s/v4_bad.umbf", dir);

    /* 1. Multi-frame UMBF v4 exact round-trip across materials, placements, lenses, studio, plane, and reflect. */
    uint8_t img3[4 * 4 * 4];
    fill_img(img3, 4, 4, 40, 160, 230);
    umber_capture_image imgs[1] = {{.ref = 3, .width = 4, .height = 4, .rgba = img3}};
    umber_face faces[2] = {
        {.path = font_path, .weight = 400, .family = 0, .group = 0},
        {.path = font_path, .weight = 700, .family = 2, .group = 1},
    };
    umber_capture_name names[2] = {{10, "glass-a"}, {11, "lens-b"}};

    umber_material mats[2] = {umber_default_material(), umber_default_material()};
    mats[0].transmission = 0.92f;
    mats[0].frost = 8.0f;
    mats[0].refraction = 6.5f;
    mats[0].rim_band = 14.0f;
    mats[0].rim_softness = 18.0f;
    mats[0].tint[3] = 0.22f;
    mats[1].base_colour[0] = 0.3f;
    mats[1].base_colour[1] = 0.5f;
    mats[1].base_colour[2] = 0.7f;
    mats[1].base_colour[3] = 1.0f;

    umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(1)};
    pls[0].backdrop = UMBER_BACKDROP_SCREEN;
    pls[0].reflect_sources = (1u << 0) | (1u << 3);
    pls[1].backdrop = 0;
    pls[1].reflect_sources = 0u;

    umber_lens lenses[1] = {{
        .deviation = 6.0f,
        .reach = 7.5f,
        .band = 12.0f,
        .scatter = 1.25f,
        .vivid = 0.15f,
        .opacity = 0.95f,
        .fold = 0.1f,
        .waist = 8.0f,
        .span = 20.0f,
        .tint = {0.88f, 0.94f, 1.0f, 0.25f},
        .backdrop = UMBER_BACKDROP_SCREEN,
        .fallbacks = 0,
        .rim_curve = 0.45f,
        .reflect_sources = (1u << 1) | (1u << 31),
    }};
    umber_studio studio = umber_default_studio();
    studio.light_count = 2;
    studio.shadow_alpha = 0.28f;

    const char *txt = "V4";
    umber_command f0_cmds[6] = {
        {.kind = UMBER_IMAGE,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = 32,
         .h = 32,
         .colour = UINT32_MAX,
         .ref = 3,
         .plane = 0,
         .reflect = 0},
        {.kind = UMBER_TEXT,
         .element = 2,
         .x = 4,
         .y = 4,
         .w = 40,
         .h = 16,
         .colour = UINT32_MAX,
         .p = {12.0f, 700.0f, 0.0f},
         .ref = 2,
         .length = 2,
         .text = txt,
         .plane = 0,
         .reflect = 1},
        {.kind = UMBER_MATERIAL,
         .element = 10,
         .x = 12,
         .y = 12,
         .w = 64,
         .h = 48,
         .radii = {8, 8, 8, 8},
         .ref = 0,
         .plane = 1,
         .reflect = UMBER_UNREFLECTED},
        {.kind = UMBER_LENS,
         .element = 11,
         .x = 84,
         .y = 12,
         .w = 56,
         .h = 48,
         .radii = {8, 8, 8, 8},
         .ref = 0,
         .plane = 2,
         .reflect = 31},
        {.kind = UMBER_FILL,
         .element = 12,
         .x = 10,
         .y = 70,
         .w = 40,
         .h = 20,
         .colour = RGBA(200, 40, 60, 255),
         .plane = 65535,
         .reflect = 42},
        {.kind = UMBER_MATERIAL, .element = 13, .x = 60, .y = 70, .w = 40, .h = 20, .ref = 1, .plane = 0, .reflect = 1},
    };
    umber_command f1_cmds[1] = {
        {.kind = UMBER_FILL, .element = 20, .x = 0, .y = 0, .w = 160, .h = 100, .colour = RGBA(12, 18, 24, 255)},
    };
    umber_frame rt_frames[2] = {
        {
            .commands = f0_cmds,
            .count = 6,
            .lenses = lenses,
            .lens_count = 1,
            .clear = RGBA(8, 10, 14, 255),
            .materials = mats,
            .material_count = 2,
            .placements = pls,
            .placement_count = 2,
            .studio = &studio,
        },
        {.commands = f1_cmds, .count = 1, .clear = RGBA(4, 6, 8, 255)},
    };
    umber_capture rt_cap = {
        .width = 160,
        .height = 100,
        .faces = faces,
        .face_count = 2,
        .images = imgs,
        .image_count = 1,
        .names = names,
        .name_count = 2,
        .frames = rt_frames,
        .frame_count = 2,
    };
    assert(umber_capture_write(path, &rt_cap, why, sizeof why) == 1);
    FILE *fp = fopen(path, "rb");
    assert(fp != NULL);
    uint8_t hdr96[96];
    assert(fread(hdr96, 1, sizeof hdr96, fp) == sizeof hdr96 && fclose(fp) == 0);
    assert(get_le32(hdr96 + 4) == UMBER_CAPTURE_VERSION_V4);
    assert(get_le32(hdr96 + 68) == 200u);
    assert(get_le32(hdr96 + 72) == 88u);
    assert(get_le32(hdr96 + 76) == 232u);

    umber_capture loaded = {0};
    assert(umber_capture_read(path, &loaded, why, sizeof why) == 1);
    assert(loaded.frame_count == 2);
    assert(loaded.frames[0].count == 6 && loaded.frames[0].lens_count == 1 && loaded.frames[0].material_count == 2 &&
           loaded.frames[0].placement_count == 2 && loaded.frames[0].studio != NULL);
    assert(material_eq_exact(&loaded.frames[0].materials[0], &mats[0]));
    assert(material_eq_exact(&loaded.frames[0].materials[1], &mats[1]));
    assert(placement_eq_exact(&loaded.frames[0].placements[0], &pls[0]));
    assert(placement_eq_exact(&loaded.frames[0].placements[1], &pls[1]));
    assert(lens_eq_exact(&loaded.frames[0].lenses[0], &lenses[0]));
    assert(studio_eq_exact(loaded.frames[0].studio, &studio));
    for (uint32_t k = 0; k < 6; k++) {
        assert(loaded.frames[0].commands[k].plane == f0_cmds[k].plane);
        assert(loaded.frames[0].commands[k].reflect == f0_cmds[k].reflect);
    }
    assert(loaded.frames[1].count == 1 && loaded.frames[1].material_count == 0 &&
           loaded.frames[1].placement_count == 0 && loaded.frames[1].studio == NULL);
    assert(loaded.frames[1].commands[0].plane == 0 && loaded.frames[1].commands[0].reflect == 0);
    umber_capture_free(&loaded);

    /* 2. Lens-only v4 upgrade (no materials/placements/studio) and exact byte size verification. */
    umber_lens lo_lens = {
        .deviation = 5.0f,
        .reach = 4.0f,
        .band = 8.0f,
        .scatter = 1.0f,
        .opacity = 1.0f,
        .tint = {0.9f, 0.95f, 1.0f, 0.2f},
        .backdrop = UMBER_BACKDROP_SCREEN,
        .rim_curve = 0.25f,
        .reflect_sources = 0x5u,
    };
    umber_command lo_cmds[2] = {
        {.kind = UMBER_FILL,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = 64,
         .h = 64,
         .colour = RGBA(10, 20, 30, 255),
         .plane = 0,
         .reflect = UMBER_UNREFLECTED},
        {.kind = UMBER_LENS, .element = 2, .x = 8, .y = 8, .w = 48, .h = 48, .ref = 0, .plane = 1, .reflect = 0},
    };
    umber_frame lo_fr = {.commands = lo_cmds, .count = 2, .lenses = &lo_lens, .lens_count = 1};
    umber_capture lo_cap = {.width = 64, .height = 64, .frames = &lo_fr, .frame_count = 1};
    assert(umber_capture_write(bad_path, &lo_cap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long lo_sz = ftell(fp);
    assert(lo_sz == 48 + 40 + 20 + 68 + 2 * 80 + 4 + 12);
    rewind(fp);
    uint8_t lo_hdr[80];
    assert(fread(lo_hdr, 1, sizeof lo_hdr, fp) == sizeof lo_hdr && fclose(fp) == 0);
    assert(get_le32(lo_hdr + 4) == UMBER_CAPTURE_VERSION_V4);
    assert(get_le32(lo_hdr + 68) == 196u && get_le32(lo_hdr + 72) == 88u);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 1);
    assert(loaded.frames[0].lens_count == 1 && lens_eq_exact(&loaded.frames[0].lenses[0], &lo_lens));
    assert(loaded.frames[0].commands[0].plane == 0 && loaded.frames[0].commands[0].reflect == UMBER_UNREFLECTED);
    assert(loaded.frames[0].commands[1].plane == 1 && loaded.frames[0].commands[1].reflect == 0);
    umber_capture_free(&loaded);

    /* 3. Real Vulkan 0-diff screen-space backdrop capture/replay parity, ablation, and filter remapping. */
    const int W = 192, H = 128;
    umber_vulkan_options vopts = {.frames_in_flight = 2, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&vopts, why, sizeof why);
    assert(b != NULL);
    umber_face face = {.path = font_path, .weight = 400, .family = 0};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_LENSES | UMBER_RECORD_PASSES);

    umber_material glass = umber_default_material();
    glass.transmission = 0.92f;
    glass.frost = 6.0f;
    glass.refraction = 8.0f;
    glass.ior = 1.5f;
    glass.rim_band = 12.0f;
    glass.rim_softness = 8.0f;
    glass.tint[0] = 0.92f;
    glass.tint[1] = 0.96f;
    glass.tint[2] = 1.0f;
    glass.tint[3] = 0.18f;
    umber_material_placement ss_pls[2] = {umber_default_placement(0), umber_default_placement(0)};
    ss_pls[0].backdrop = UMBER_BACKDROP_SCREEN;
    ss_pls[0].reflect_sources = 1u << 0;
    ss_pls[1].backdrop = UMBER_BACKDROP_SCREEN;
    ss_pls[1].reflect_sources = 0u;
    umber_lens ss_lens = {
        .deviation = 5.0f,
        .reach = 6.0f,
        .band = 10.0f,
        .scatter = 1.0f,
        .opacity = 1.0f,
        .tint = {0.9f, 0.95f, 1.0f, 0.2f},
        .backdrop = UMBER_BACKDROP_SCREEN,
        .rim_curve = 0.4f,
        .reflect_sources = 1u << 1,
    };
    umber_command ss_cmds[9] = {
        {.kind = UMBER_FILL,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = (float)W,
         .h = (float)H,
         .colour = RGBA(14, 18, 28, 255),
         .plane = 0,
         .reflect = 0},
        {.kind = UMBER_MATERIAL,
         .element = 10,
         .x = 12,
         .y = 16,
         .w = 68,
         .h = 72,
         .radii = {10, 10, 10, 10},
         .ref = 0,
         .plane = 1},
        {.kind = UMBER_FILL,
         .element = 11,
         .x = 64,
         .y = 24,
         .w = 24,
         .h = 56,
         .colour = RGBA(0, 235, 235, 255),
         .plane = 1,
         .reflect = 0},
        {.kind = UMBER_MATERIAL,
         .element = 12,
         .x = 58,
         .y = 20,
         .w = 62,
         .h = 68,
         .radii = {10, 10, 10, 10},
         .ref = 1,
         .plane = 2},
        {.kind = UMBER_LENS,
         .element = 13,
         .x = 126,
         .y = 20,
         .w = 56,
         .h = 68,
         .radii = {10, 10, 10, 10},
         .ref = 0,
         .plane = 1},
        {.kind = UMBER_FILL,
         .element = 20,
         .x = 24,
         .y = 30,
         .w = 32,
         .h = 32,
         .colour = RGBA(240, 30, 40, 255),
         .plane = 0,
         .reflect = 0},
        {.kind = UMBER_FILL,
         .element = 21,
         .x = 30,
         .y = 58,
         .w = 28,
         .h = 24,
         .colour = RGBA(30, 240, 60, 255),
         .plane = 0,
         .reflect = UMBER_UNREFLECTED},
        {.kind = UMBER_FILL,
         .element = 22,
         .x = 134,
         .y = 32,
         .w = 36,
         .h = 36,
         .colour = RGBA(30, 90, 245, 255),
         .plane = 0,
         .reflect = 1},
        {.kind = UMBER_FILL,
         .element = 99,
         .x = 4,
         .y = 102,
         .w = 24,
         .h = 18,
         .colour = RGBA(230, 190, 40, 255),
         .plane = 0,
         .reflect = UMBER_UNREFLECTED},
    };
    umber_frame ss_fr = {
        .commands = ss_cmds,
        .count = 9,
        .lenses = &ss_lens,
        .lens_count = 1,
        .clear = RGBA(6, 8, 12, 255),
        .materials = &glass,
        .material_count = 1,
        .placements = ss_pls,
        .placement_count = 2,
    };
    umber_capture_name ss_names[4] = {
        {10, "mat-plane1"},
        {12, "mat-plane2"},
        {13, "lens-plane1"},
        {99, "footer-pill"},
    };
    size_t px_bytes = (size_t)W * (size_t)H * 4u;
    uint8_t *live_px = calloc(px_bytes, 1);
    uint8_t *replay_px = calloc(px_bytes, 1);
    umber_record *rec_live = calloc(1, sizeof *rec_live);
    umber_record *rec_rep = calloc(1, sizeof *rec_rep);
    assert(live_px && replay_px && rec_live && rec_rep);

    umber_target_capture(t);
    assert(umber_draw(g, t, &ss_fr, rec_live) && umber_finish(g, rec_live) && umber_target_read(t, live_px, px_bytes));
    assert(rec_live->lenses == 3 && rec_live->lens_fallbacks == 0 && rec_live->pass_breaks == 0);
    assert(rec_live->backdrop_passes >= 2 && rec_live->lens_row_count == 3);
    for (uint32_t i = 0; i < 3; i++) {
        assert(rec_live->lens_rows[i].backdrop == UMBER_BACKDROP_SCREEN);
    }

    /* Keep <dir>/v4_screen_space.umbf in scratch so tests/run.py exercises the standalone CLI on it. */
    char ss_path[512];
    snprintf(ss_path, sizeof ss_path, "%s/v4_screen_space.umbf", dir);
    umber_capture ss_cap = {
        .width = W,
        .height = H,
        .faces = &face,
        .face_count = 1,
        .names = ss_names,
        .name_count = 4,
        .frames = &ss_fr,
        .frame_count = 1,
    };
    assert(umber_capture_write(ss_path, &ss_cap, why, sizeof why) == 1);
    assert(umber_capture_read(ss_path, &loaded, why, sizeof why) == 1);

    umber_target_capture(t);
    assert(umber_draw(g, t, &loaded.frames[0], rec_rep) && umber_finish(g, rec_rep) &&
           umber_target_read(t, replay_px, px_bytes));
    assert(memcmp(live_px, replay_px, px_bytes) == 0);
    assert(rec_rep->lenses == 3 && rec_rep->lens_fallbacks == 0 && rec_rep->pass_breaks == 0);
    assert(rec_rep->backdrop_passes == rec_live->backdrop_passes && rec_rep->lens_row_count == 3);
    for (uint32_t i = 0; i < 3; i++) {
        assert(rec_rep->lens_rows[i].backdrop == UMBER_BACKDROP_SCREEN);
    }

    umber_faults(g, 0u);
    umber_autopsy_report rep = {0};
    umber_autopsy_options aopts = {
        .rounds = 2,
        .warmup_disabled = true,
        .glass = UMBER_GLASS_FULL,
        .optimizer_disable = UMBER_OPT_NO_BATCH,
        .verify_optimizer_pixels = true,
    };
    assert(umber_autopsy_run(g, t, &loaded, &aopts, &rep, why, sizeof why) == 1);
    assert(rep.full.lenses == 3 && rep.full.lens_fallbacks == 0 && rep.full.pass_breaks == 0);
    assert(rep.optimizer_pixels_verified);
    umber_autopsy_free(&rep);

    uint32_t drop99 = 99;
    umber_autopsy_report rep_f = {0};
    umber_autopsy_options fopts = {
        .rounds = 2,
        .warmup_disabled = true,
        .no_elements = true,
        .no_primitives = true,
        .glass = UMBER_GLASS_FULL,
        .filter = {.without_elements = &drop99, .without_element_count = 1},
    };
    assert(umber_autopsy_run(g, t, &loaded, &fopts, &rep_f, why, sizeof why) == 1);
    assert(rep_f.full.lenses == 3 && rep_f.full.lens_fallbacks == 0 && rep_f.full.pass_breaks == 0);
    umber_autopsy_free(&rep_f);
    umber_capture_free(&loaded);

    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_forget_record(g, rec_live);
    umber_forget_record(g, rec_rep);
    free(rec_live);
    free(rec_rep);
    free(live_px);
    free(replay_px);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* 4. Negative checksum-valid wire mutations on v4, v3, and v2 records. */
    umber_material m0 = umber_default_material();
    umber_material_placement p4 = umber_default_placement(0);
    p4.backdrop = UMBER_BACKDROP_SCREEN;
    p4.reflect_sources = 3u;
    umber_command c4 = {
        .kind = UMBER_MATERIAL, .element = 1, .x = 4, .y = 4, .w = 40, .h = 40, .ref = 0, .plane = 1, .reflect = 2};
    umber_frame fr4 = {
        .commands = &c4, .count = 1, .materials = &m0, .material_count = 1, .placements = &p4, .placement_count = 1};
    umber_capture cap4 = {.width = 64, .height = 64, .frames = &fr4, .frame_count = 1};
    assert(umber_capture_write(bad_path, &cap4, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long sz4 = ftell(fp);
    assert(sz4 == 48 + 40 + 20 + 80 + 4 + 12 + 196 + 88);
    rewind(fp);
    uint8_t buf4[488], mut4[489];
    assert(fread(buf4, 1, sizeof buf4, fp) == sizeof buf4 && fclose(fp) == 0);

    memcpy(mut4, buf4, sizeof buf4);
    put_le32(mut4 + 72, 84u);
    write_rehashed_umbf(bad_path, mut4, sizeof buf4);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "record sizes") != NULL);

    memcpy(mut4, buf4, sizeof buf4);
    mut4[48 + 40 + 20 + 79] = 1u; /* non-zero command reserved byte */
    write_rehashed_umbf(bad_path, mut4, sizeof buf4);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "command 0") != NULL);

    memcpy(mut4, buf4, sizeof buf4);
    write_rehashed_umbf(bad_path, mut4, sizeof buf4 - 4);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0);

    memcpy(mut4, buf4, sizeof buf4);
    mut4[sizeof buf4] = 0u;
    write_rehashed_umbf(bad_path, mut4, sizeof mut4);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0);

    /* Minimal v3 capture: reject placement_record_bytes=88 and forged UMBER_BACKDROP_SCREEN. */
    umber_material_placement p3 = umber_default_placement(0);
    umber_command c3 = {.kind = UMBER_MATERIAL, .element = 1, .x = 4, .y = 4, .w = 40, .h = 40, .ref = 0};
    umber_frame fr3 = {
        .commands = &c3, .count = 1, .materials = &m0, .material_count = 1, .placements = &p3, .placement_count = 1};
    umber_capture cap3 = {.width = 64, .height = 64, .frames = &fr3, .frame_count = 1};
    assert(umber_capture_write(bad_path, &cap3, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    assert(ftell(fp) == 48 + 40 + 20 + 76 + 4 + 12 + 196 + 84);
    rewind(fp);
    uint8_t buf3[480], mut3[480];
    assert(fread(buf3, 1, sizeof buf3, fp) == sizeof buf3 && fclose(fp) == 0);
    assert(get_le32(buf3 + 4) == UMBER_CAPTURE_VERSION_V3);

    memcpy(mut3, buf3, sizeof buf3);
    put_le32(mut3 + 72, 88u);
    write_rehashed_umbf(bad_path, mut3, sizeof buf3);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "record sizes") != NULL);

    memcpy(mut3, buf3, sizeof buf3);
    put_le32(mut3 + 400, UMBER_BACKDROP_SCREEN);
    write_rehashed_umbf(bad_path, mut3, sizeof buf3);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "placement 0") != NULL);

    /* Minimal v2 capture: reject forged lens.backdrop = UMBER_BACKDROP_SCREEN. */
    umber_lens l2 = {.deviation = 4.0f, .opacity = 1.0f, .backdrop = 0, .rim_curve = 0.5f};
    umber_command c2 = {.kind = UMBER_LENS, .element = 1, .x = 4, .y = 4, .w = 40, .h = 40, .ref = 0};
    umber_frame fr2 = {.commands = &c2, .count = 1, .lenses = &l2, .lens_count = 1};
    umber_capture cap2 = {.width = 64, .height = 64, .frames = &fr2, .frame_count = 1};
    assert(umber_capture_write(bad_path, &cap2, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    assert(ftell(fp) == 48 + 20 + 64 + 76);
    rewind(fp);
    uint8_t buf2[208];
    assert(fread(buf2, 1, sizeof buf2, fp) == sizeof buf2 && fclose(fp) == 0);
    assert(get_le32(buf2 + 4) == UMBER_CAPTURE_VERSION_V2);
    put_le32(buf2 + 68 + 52, UMBER_BACKDROP_SCREEN);
    write_rehashed_umbf(bad_path, buf2, sizeof buf2);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "lens 0") != NULL);

    puts("test_v4_capture_screen_space_and_parity OK");
}

static void test_face_blob_deduplication(const char *font_path, const char *dir) {
    char path[512], bad_path[512], why[512] = "";
    snprintf(path, sizeof path, "%s/face_dedup.umbf", dir);
    snprintf(bad_path, sizeof bad_path, "%s/face_dedup_bad.umbf", dir);

    FILE *fp = fopen(font_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long fsz_long = ftell(fp);
    assert(fsz_long > 1000);
    size_t font_size = (size_t)fsz_long;
    rewind(fp);
    uint8_t *font_bytes = malloc(font_size);
    uint8_t *font_copy = malloc(font_size);
    assert(font_bytes != NULL && font_copy != NULL && fread(font_bytes, 1, font_size, fp) == font_size &&
           fclose(fp) == 0);
    memcpy(font_copy, font_bytes, font_size);

    /* 1. Six path-backed faces (2 groups x 3 families) share one embedded blob and replay cleanly. */
    umber_face six_faces[6] = {
        {.path = font_path, .index = 0, .weight = 400, .family = 0, .group = 0},
        {.path = font_path, .index = 0, .weight = 500, .family = 1, .group = 0},
        {.path = font_path, .index = 0, .weight = 700, .family = 2, .group = 0},
        {.path = font_path, .index = 0, .weight = 400, .family = 0, .group = 1},
        {.path = font_path, .index = 0, .weight = 500, .family = 1, .group = 1},
        {.path = font_path, .index = 0, .weight = 700, .family = 2, .group = 1},
    };
    const char *s0 = "Group0 Fam0";
    const char *s1 = "Group0 Fam1";
    const char *s2 = "Group1 Fam2";
    umber_command txt_cmds[3] = {
        {.kind = UMBER_TEXT,
         .element = 1,
         .x = 8,
         .y = 8,
         .w = 180,
         .h = 24,
         .colour = UINT32_MAX,
         .p = {14.0f, 400.0f, 0.0f},
         .ref = 0,
         .length = (uint32_t)strlen(s0),
         .text = s0},
        {.kind = UMBER_TEXT,
         .element = 2,
         .x = 8,
         .y = 36,
         .w = 180,
         .h = 24,
         .colour = UINT32_MAX,
         .p = {14.0f, 500.0f, 0.0f},
         .ref = 1,
         .length = (uint32_t)strlen(s1),
         .text = s1},
        {.kind = UMBER_TEXT,
         .element = 3,
         .x = 8,
         .y = 64,
         .w = 180,
         .h = 24,
         .colour = UINT32_MAX,
         .p = {14.0f, 700.0f, 0.0f},
         .ref = 2,
         .length = (uint32_t)strlen(s2),
         .text = s2},
    };
    umber_frame txt_fr = {.commands = txt_cmds, .count = 3, .clear = RGBA(10, 14, 20, 255)};
    umber_capture six_cap = {
        .width = 220,
        .height = 100,
        .faces = six_faces,
        .face_count = 6,
        .frames = &txt_fr,
        .frame_count = 1,
    };
    assert(umber_capture_write(path, &six_cap, why, sizeof why) == 1);

    fp = fopen(path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    long six_file_sz = ftell(fp);
    rewind(fp);
    uint8_t six_hdr[48];
    assert(fread(six_hdr, 1, sizeof six_hdr, fp) == sizeof six_hdr && fclose(fp) == 0);
    size_t text_pool_sz = strlen(s0) + strlen(s1) + strlen(s2);
    size_t expect_six_sz = 48u + (24u + font_size) + 5u * 28u + 20u + 3u * 76u + text_pool_sz;
    assert((size_t)six_file_sz == expect_six_sz);
    assert((size_t)six_file_sz < font_size + 1024u && (size_t)six_file_sz * 5u < 6u * font_size);
    assert(get_le32(six_hdr + 4) == UMBER_CAPTURE_VERSION);
    assert(get_le32(six_hdr + 8) == UMBER_CAPTURE_FLAG_FACE_DEDUP);

    umber_capture loaded = {0};
    assert(umber_capture_read(path, &loaded, why, sizeof why) == 1);
    assert(loaded.face_count == 6);
    for (uint32_t i = 0; i < 6; i++) {
        assert(loaded.faces[i].data != NULL && loaded.faces[i].data == loaded.faces[0].data);
        assert(loaded.faces[i].size == font_size);
        assert(memcmp(loaded.faces[i].data, font_bytes, font_size) == 0);
        assert(loaded.faces[i].index == six_faces[i].index);
        assert(loaded.faces[i].weight == six_faces[i].weight);
        assert(loaded.faces[i].family == six_faces[i].family);
        assert(loaded.faces[i].group == six_faces[i].group);
    }

    /* Replay loaded 6-face capture through umber_open, umber_draw, and umber_autopsy_run. */
    mock_backend *mb = calloc(1, sizeof *mb);
    assert(mb != NULL);
    mb->base.ops = &MOCK_OPS;
    mb->gpu_timed = true;
    umber *g = umber_open(&mb->base, loaded.faces, (int)loaded.face_count, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb->base, loaded.width, loaded.height, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_record rec = {0};
    assert(umber_draw(g, t, &loaded.frames[0], &rec) == 1 && umber_finish(g, &rec) == 1);
    assert(rec.glyphs_drawn > 0);
    umber_autopsy_options aopts = {
        .rounds = 1, .warmup = 0, .warmup_disabled = true, .no_primitives = true, .no_elements = true};
    umber_autopsy_report rep = {0};
    assert(umber_autopsy_run(g, t, &loaded, &aopts, &rep, why, sizeof why) == 1);
    assert(rep.full.glyphs_drawn > 0);
    umber_autopsy_free(&rep);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&mb->base);
    umber_capture_free(&loaded);
    assert(loaded.owned == NULL && loaded.face_count == 0);

    /* 2. Mixed data pointers, distinct memory copies, path-backed duplicates, second distinct blob, and indices. */
    uint8_t alt_blob[256];
    uint8_t alt_blob2[256];
    for (size_t i = 0; i < sizeof alt_blob; i++) {
        alt_blob[i] = (uint8_t)((i * 37u + 11u) & 0xffu);
        alt_blob2[i] = (uint8_t)((i * 53u + 7u) & 0xffu);
    }
    umber_frame empty_fr = {.clear = 0};
    umber_face mixed_faces[7] = {
        {.data = font_bytes, .size = font_size, .index = 0, .weight = 400, .family = 0, .group = 0},
        {.data = font_bytes, .size = font_size, .index = 1, .weight = 500, .family = 1, .group = 0},
        {.data = font_copy, .size = font_size, .index = 2, .weight = 700, .family = 2, .group = 0},
        {.path = font_path, .index = 3, .weight = 400, .family = 0, .group = 1},
        {.data = alt_blob, .size = sizeof alt_blob, .index = 0, .weight = 400, .family = 3, .group = 1},
        {.data = alt_blob, .size = sizeof alt_blob, .index = 4, .weight = 600, .family = 4, .group = 1},
        {.path = font_path, .index = 5, .weight = 700, .family = 5, .group = 1},
    };
    umber_capture mixed_cap = {
        .width = 64,
        .height = 64,
        .faces = mixed_faces,
        .face_count = 7,
        .frames = &empty_fr,
        .frame_count = 1,
    };
    assert(umber_capture_write(path, &mixed_cap, why, sizeof why) == 1);
    fp = fopen(path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    assert((size_t)ftell(fp) == 48u + (24u + font_size) + (24u + sizeof alt_blob) + 5u * 28u + 20u);
    fclose(fp);
    assert(umber_capture_read(path, &loaded, why, sizeof why) == 1);
    assert(loaded.face_count == 7);
    for (uint32_t i = 0; i < 7; i++) {
        assert(loaded.faces[i].index == mixed_faces[i].index);
        assert(loaded.faces[i].weight == mixed_faces[i].weight);
        assert(loaded.faces[i].family == mixed_faces[i].family);
        assert(loaded.faces[i].group == mixed_faces[i].group);
        if (i == 4 || i == 5) {
            assert(loaded.faces[i].data == loaded.faces[4].data);
            assert(loaded.faces[i].data != loaded.faces[0].data);
            assert(loaded.faces[i].size == sizeof alt_blob);
            assert(memcmp(loaded.faces[i].data, alt_blob, sizeof alt_blob) == 0);
        } else {
            assert(loaded.faces[i].data == loaded.faces[0].data);
            assert(loaded.faces[i].size == font_size);
            assert(memcmp(loaded.faces[i].data, font_bytes, font_size) == 0);
        }
    }
    umber_capture_free(&loaded);

    /* 3. Distinct-only faces keep flags == 0 and legacy inline wire layout. */
    umber_face uniq_faces[2] = {
        {.data = alt_blob, .size = sizeof alt_blob, .index = 0, .weight = 400, .family = 0, .group = 0},
        {.data = alt_blob2, .size = sizeof alt_blob2, .index = 1, .weight = 700, .family = 1, .group = 1},
    };
    umber_capture uniq_cap = {
        .width = 64,
        .height = 64,
        .faces = uniq_faces,
        .face_count = 2,
        .frames = &empty_fr,
        .frame_count = 1,
    };
    assert(umber_capture_write(path, &uniq_cap, why, sizeof why) == 1);
    fp = fopen(path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    size_t uniq_sz = (size_t)ftell(fp);
    assert(uniq_sz == 48u + (24u + sizeof alt_blob) + (24u + sizeof alt_blob2) + 20u);
    rewind(fp);
    uint8_t *uniq_raw = malloc(uniq_sz);
    assert(uniq_raw != NULL && fread(uniq_raw, 1, uniq_sz, fp) == uniq_sz && fclose(fp) == 0);
    assert(get_le32(uniq_raw + 8) == 0u);
    assert(umber_capture_read(path, &loaded, why, sizeof why) == 1);
    assert(loaded.face_count == 2 && loaded.faces[0].data != loaded.faces[1].data);
    assert(memcmp(loaded.faces[0].data, alt_blob, sizeof alt_blob) == 0);
    assert(memcmp(loaded.faces[1].data, alt_blob2, sizeof alt_blob2) == 0);
    umber_capture_free(&loaded);

    /* 4. Legacy flags == 0 file with duplicate inline blobs remains readable. */
    memcpy(uniq_raw + 48u + 24u + sizeof alt_blob + 24u, alt_blob, sizeof alt_blob);
    write_rehashed_umbf(bad_path, uniq_raw, uniq_sz);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 1);
    assert(loaded.face_count == 2 && loaded.faces[0].data != loaded.faces[1].data);
    assert(memcmp(loaded.faces[0].data, alt_blob, sizeof alt_blob) == 0);
    assert(memcmp(loaded.faces[1].data, alt_blob, sizeof alt_blob) == 0);
    umber_capture_free(&loaded);
    free(uniq_raw);

    /* 5. Preflight limit estimation: 100 faces sharing one 6 MiB buffer (600 MiB raw > 512 MiB limit) succeeds. */
    size_t big_sz = 6u << 20;
    uint8_t *big_blob = malloc(big_sz);
    assert(big_blob != NULL);
    memset(big_blob, 0x5a, big_sz);
    umber_face many_faces[100];
    for (uint32_t i = 0; i < 100; i++) {
        many_faces[i] = (umber_face){
            .data = big_blob,
            .size = big_sz,
            .index = (long)(i % 4u),
            .weight = 400,
            .family = (int)i,
            .group = (int)(i / 10u),
        };
    }
    umber_capture many_cap = {
        .width = 64,
        .height = 64,
        .faces = many_faces,
        .face_count = 100,
        .frames = &empty_fr,
        .frame_count = 1,
    };
    assert(umber_capture_write(path, &many_cap, why, sizeof why) == 1);
    fp = fopen(path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    assert((size_t)ftell(fp) == 48u + (24u + big_sz) + 99u * 28u + 20u);
    fclose(fp);
    assert(umber_capture_read(path, &loaded, why, sizeof why) == 1);
    assert(loaded.face_count == 100);
    for (uint32_t i = 0; i < 100; i++) {
        assert(loaded.faces[i].data == loaded.faces[0].data && loaded.faces[i].size == big_sz);
        assert(loaded.faces[i].family == (int)i && loaded.faces[i].group == (int)(i / 10u));
    }
    umber_capture_free(&loaded);
    free(big_blob);

    /* 6. Checksum-valid negative wire mutations on flags and face blob back-references. */
    static const uint8_t SMALL_BLOB[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    umber_face neg_faces[3] = {
        {.data = SMALL_BLOB, .size = sizeof SMALL_BLOB, .index = 0, .weight = 400, .family = 0, .group = 0},
        {.data = SMALL_BLOB, .size = sizeof SMALL_BLOB, .index = 1, .weight = 500, .family = 1, .group = 0},
        {.data = SMALL_BLOB, .size = sizeof SMALL_BLOB, .index = 2, .weight = 700, .family = 2, .group = 1},
    };
    umber_capture neg_cap = {
        .width = 64,
        .height = 64,
        .faces = neg_faces,
        .face_count = 3,
        .frames = &empty_fr,
        .frame_count = 1,
    };
    assert(umber_capture_write(bad_path, &neg_cap, why, sizeof why) == 1);
    fp = fopen(bad_path, "rb");
    assert(fp != NULL && fseek(fp, 0, SEEK_END) == 0);
    /* 48 hdr + (24+16) face0 + 28 face1 + 28 face2 + 20 frame = 164 bytes. */
    assert(ftell(fp) == 164);
    rewind(fp);
    uint8_t nbuf[164], nmut[164];
    assert(fread(nbuf, 1, sizeof nbuf, fp) == sizeof nbuf && fclose(fp) == 0);

    /* 6a. Unknown header flag bit rejected. */
    memcpy(nmut, nbuf, sizeof nbuf);
    put_le32(nmut + 8, UMBER_CAPTURE_FLAG_FACE_DEDUP | 2u);
    write_rehashed_umbf(bad_path, nmut, sizeof nbuf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "header") != NULL);

    /* 6b. Cleared FACE_DEDUP flag rejects data_size == 0 back-reference. */
    memcpy(nmut, nbuf, sizeof nbuf);
    put_le32(nmut + 8, 0u);
    write_rehashed_umbf(bad_path, nmut, sizeof nbuf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "face 1") != NULL);

    /* 6c. Self-reference (face 1 -> 1) rejected. */
    memcpy(nmut, nbuf, sizeof nbuf);
    put_le32(nmut + 112, 1u);
    write_rehashed_umbf(bad_path, nmut, sizeof nbuf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "blob reference") != NULL);

    /* 6d. Forward reference (face 1 -> 2) rejected. */
    memcpy(nmut, nbuf, sizeof nbuf);
    put_le32(nmut + 112, 2u);
    write_rehashed_umbf(bad_path, nmut, sizeof nbuf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "blob reference") != NULL);

    /* 6e. Out-of-range reference (face 1 -> 999) rejected. */
    memcpy(nmut, nbuf, sizeof nbuf);
    put_le32(nmut + 112, 999u);
    write_rehashed_umbf(bad_path, nmut, sizeof nbuf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "blob reference") != NULL);

    /* 6f. Chained back-reference (face 2 -> face 1, where face 1 is itself a back-ref) rejected. */
    memcpy(nmut, nbuf, sizeof nbuf);
    put_le32(nmut + 140, 1u);
    write_rehashed_umbf(bad_path, nmut, sizeof nbuf);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "blob reference") != NULL);

    /* 6g. Truncated back-reference (EOF immediately after face 1 data_size == 0) rejected. */
    memcpy(nmut, nbuf, sizeof nbuf);
    put_le32(nmut + 20, 2u); /* face_count = 2 */
    write_rehashed_umbf(bad_path, nmut, 112u);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "blob reference") != NULL);

    /* 6h. Face 0 back-reference (ref == 0, no earlier inline blob) rejected. */
    uint8_t f0bad[48 + 28 + 20] = {0};
    memcpy(f0bad, nbuf, 48);
    put_le32(f0bad + 20, 1u); /* face_count = 1 */
    write_rehashed_umbf(bad_path, f0bad, sizeof f0bad);
    assert(umber_capture_read(bad_path, &loaded, why, sizeof why) == 0 && strstr(why, "blob reference") != NULL);

    free(font_bytes);
    free(font_copy);
    printf("test_face_blob_deduplication OK (6x %zu B -> %ld B)\n", font_size, six_file_sz);
}

typedef struct vk_clock_inject_cfg {
    bool active;
    VkPhysicalDeviceType device_type;
    uint32_t api_version; /* 0 keeps real lavapipe apiVersion */
    bool adv_drm;
    bool has_primary;
    int64_t primary_major;
    int64_t primary_minor;
    bool has_render;
    int64_t render_major;
    int64_t render_minor;
    bool adv_pci;
    uint32_t pci_domain;
    uint32_t pci_bus;
    uint32_t pci_device;
    uint32_t pci_function;
} vk_clock_inject_cfg;

static struct {
    void *lib;
    PFN_vkGetInstanceProcAddr real_gipa;
    PFN_vkEnumerateDeviceExtensionProperties real_enum_ext;
    PFN_vkGetPhysicalDeviceProperties real_props;
    PFN_vkGetPhysicalDeviceProperties2 real_props2;
    PFN_vkGetDeviceProcAddr real_gdpa;
    PFN_vkQueueSubmit real_submit;
    PFN_vkQueueSubmit2 real_submit2;
    vk_clock_inject_cfg cfg;
    bool has_recovery_cfg;
    vk_clock_inject_cfg recovery_cfg;
    uint32_t lost_after_submits;
    uint32_t lost_injected;
} g_clk_vk;

static void clk_vk_load_real(void) {
    if (g_clk_vk.real_gipa != NULL) {
        return;
    }
    g_clk_vk.lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    assert(g_clk_vk.lib != NULL);
    g_clk_vk.real_gipa = (PFN_vkGetInstanceProcAddr)dlsym(g_clk_vk.lib, "vkGetInstanceProcAddr");
    assert(g_clk_vk.real_gipa != NULL);
}

#ifdef VK_EXT_PHYSICAL_DEVICE_DRM_EXTENSION_NAME
#define TEST_HAVE_VK_DRM 1
#else
#define TEST_HAVE_VK_DRM 0
#endif
#ifdef VK_EXT_PCI_BUS_INFO_EXTENSION_NAME
#define TEST_HAVE_VK_PCI 1
#else
#define TEST_HAVE_VK_PCI 0
#endif

static VKAPI_ATTR VkResult VKAPI_CALL clk_vk_enum_dev_ext(VkPhysicalDevice phys, const char *layer, uint32_t *count,
                                                          VkExtensionProperties *props) {
    assert(g_clk_vk.real_enum_ext != NULL);
    if (!g_clk_vk.cfg.active || layer != NULL) {
        return g_clk_vk.real_enum_ext(phys, layer, count, props);
    }
#if !TEST_HAVE_VK_DRM && !TEST_HAVE_VK_PCI
    return g_clk_vk.real_enum_ext(phys, layer, count, props);
#else
    uint32_t real_n = 0;
    VkResult r = g_clk_vk.real_enum_ext(phys, NULL, &real_n, NULL);
    if (r != VK_SUCCESS) {
        return r;
    }
    VkExtensionProperties *tmp = real_n > 0 ? calloc(real_n, sizeof *tmp) : NULL;
    assert(real_n == 0 || tmp != NULL);
    uint32_t got = real_n;
    if (real_n > 0) {
        r = g_clk_vk.real_enum_ext(phys, NULL, &got, tmp);
        if (r != VK_SUCCESS && r != VK_INCOMPLETE) {
            free(tmp);
            return r;
        }
    }
#if TEST_HAVE_VK_DRM
    bool need_drm = g_clk_vk.cfg.adv_drm;
#endif
#if TEST_HAVE_VK_PCI
    bool need_pci = g_clk_vk.cfg.adv_pci;
#endif
    for (uint32_t i = 0; i < got; i++) {
#if TEST_HAVE_VK_DRM
        if (strcmp(tmp[i].extensionName, VK_EXT_PHYSICAL_DEVICE_DRM_EXTENSION_NAME) == 0) {
            need_drm = false;
        }
#endif
#if TEST_HAVE_VK_PCI
        if (strcmp(tmp[i].extensionName, VK_EXT_PCI_BUS_INFO_EXTENSION_NAME) == 0) {
            need_pci = false;
        }
#endif
    }
    uint32_t extra = 0;
#if TEST_HAVE_VK_DRM
    extra += need_drm ? 1u : 0u;
#endif
#if TEST_HAVE_VK_PCI
    extra += need_pci ? 1u : 0u;
#endif
    uint32_t total = got + extra;
    if (props == NULL) {
        *count = total;
        free(tmp);
        return VK_SUCCESS;
    }
    uint32_t cap = *count;
    uint32_t out_n = 0;
    for (uint32_t i = 0; i < got && out_n < cap; i++) {
        props[out_n++] = tmp[i];
    }
    free(tmp);
#if TEST_HAVE_VK_DRM
    if (need_drm && out_n < cap) {
        memset(&props[out_n], 0, sizeof props[out_n]);
        snprintf(props[out_n].extensionName, sizeof props[out_n].extensionName, "%s",
                 VK_EXT_PHYSICAL_DEVICE_DRM_EXTENSION_NAME);
        props[out_n].specVersion = 1;
        out_n++;
    }
#endif
#if TEST_HAVE_VK_PCI
    if (need_pci && out_n < cap) {
        memset(&props[out_n], 0, sizeof props[out_n]);
        snprintf(props[out_n].extensionName, sizeof props[out_n].extensionName, "%s",
                 VK_EXT_PCI_BUS_INFO_EXTENSION_NAME);
        props[out_n].specVersion = 2;
        out_n++;
    }
#endif
    *count = out_n;
    return out_n < total ? VK_INCOMPLETE : VK_SUCCESS;
#endif
}

static VKAPI_ATTR void VKAPI_CALL clk_vk_get_props(VkPhysicalDevice phys, VkPhysicalDeviceProperties *props) {
    assert(g_clk_vk.real_props != NULL);
    g_clk_vk.real_props(phys, props);
    if (g_clk_vk.cfg.active) {
        props->deviceType = g_clk_vk.cfg.device_type;
        if (g_clk_vk.cfg.api_version != 0) {
            props->apiVersion = g_clk_vk.cfg.api_version;
        }
    }
}

static VKAPI_ATTR void VKAPI_CALL clk_vk_get_props2(VkPhysicalDevice phys, VkPhysicalDeviceProperties2 *props2) {
    assert(g_clk_vk.real_props2 != NULL);
    if (!g_clk_vk.cfg.active) {
        g_clk_vk.real_props2(phys, props2);
        return;
    }
#if TEST_HAVE_VK_DRM || TEST_HAVE_VK_PCI
#if TEST_HAVE_VK_DRM
    VkPhysicalDeviceDrmPropertiesEXT *drm = NULL;
#endif
#if TEST_HAVE_VK_PCI
    VkPhysicalDevicePCIBusInfoPropertiesEXT *pci = NULL;
#endif
    void *orig_next = props2->pNext;
    VkBaseOutStructure *saved_nodes[16];
    void *saved_next[16];
    size_t saved_n = 0;
    VkBaseOutStructure *prev = (VkBaseOutStructure *)props2;
    VkBaseOutStructure *cur = (VkBaseOutStructure *)props2->pNext;
    while (cur != NULL) {
        assert(saved_n < 16);
        saved_nodes[saved_n] = cur;
        saved_next[saved_n] = cur->pNext;
        saved_n++;
#if TEST_HAVE_VK_DRM
        if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRM_PROPERTIES_EXT) {
            drm = (VkPhysicalDeviceDrmPropertiesEXT *)cur;
            prev->pNext = cur->pNext;
            cur = (VkBaseOutStructure *)cur->pNext;
            continue;
        }
#endif
#if TEST_HAVE_VK_PCI
        if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PCI_BUS_INFO_PROPERTIES_EXT) {
            pci = (VkPhysicalDevicePCIBusInfoPropertiesEXT *)cur;
            prev->pNext = cur->pNext;
            cur = (VkBaseOutStructure *)cur->pNext;
            continue;
        }
#endif
        prev = cur;
        cur = (VkBaseOutStructure *)cur->pNext;
    }
    g_clk_vk.real_props2(phys, props2);
    props2->pNext = orig_next;
    for (size_t i = 0; i < saved_n; i++) {
        saved_nodes[i]->pNext = saved_next[i];
    }
#else
    g_clk_vk.real_props2(phys, props2);
#endif
    props2->properties.deviceType = g_clk_vk.cfg.device_type;
    if (g_clk_vk.cfg.api_version != 0) {
        props2->properties.apiVersion = g_clk_vk.cfg.api_version;
    }
#if TEST_HAVE_VK_DRM
    if (drm != NULL) {
        drm->hasPrimary = g_clk_vk.cfg.has_primary ? VK_TRUE : VK_FALSE;
        drm->primaryMajor = g_clk_vk.cfg.primary_major;
        drm->primaryMinor = g_clk_vk.cfg.primary_minor;
        drm->hasRender = g_clk_vk.cfg.has_render ? VK_TRUE : VK_FALSE;
        drm->renderMajor = g_clk_vk.cfg.render_major;
        drm->renderMinor = g_clk_vk.cfg.render_minor;
    }
#endif
#if TEST_HAVE_VK_PCI
    if (pci != NULL) {
        pci->pciDomain = g_clk_vk.cfg.pci_domain;
        pci->pciBus = g_clk_vk.cfg.pci_bus;
        pci->pciDevice = g_clk_vk.cfg.pci_device;
        pci->pciFunction = g_clk_vk.cfg.pci_function;
    }
#endif
}

static bool clk_vk_trigger_loss(void) {
    if (g_clk_vk.lost_after_submits == 0) {
        return false;
    }
    g_clk_vk.lost_after_submits--;
    if (g_clk_vk.lost_after_submits > 0) {
        return false;
    }
    if (g_clk_vk.has_recovery_cfg) {
        g_clk_vk.cfg = g_clk_vk.recovery_cfg;
        g_clk_vk.has_recovery_cfg = false;
    }
    g_clk_vk.lost_injected++;
    return true;
}

static VKAPI_ATTR VkResult VKAPI_CALL clk_vk_queue_submit(VkQueue queue, uint32_t count, const VkSubmitInfo *submits,
                                                          VkFence fence) {
    if (clk_vk_trigger_loss()) {
        return VK_ERROR_DEVICE_LOST;
    }
    assert(g_clk_vk.real_submit != NULL);
    return g_clk_vk.real_submit(queue, count, submits, fence);
}

static VKAPI_ATTR VkResult VKAPI_CALL clk_vk_queue_submit2(VkQueue queue, uint32_t count, const VkSubmitInfo2 *submits,
                                                           VkFence fence) {
    if (clk_vk_trigger_loss()) {
        return VK_ERROR_DEVICE_LOST;
    }
    assert(g_clk_vk.real_submit2 != NULL);
    return g_clk_vk.real_submit2(queue, count, submits, fence);
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL clk_vk_get_dev_proc(VkDevice dev, const char *name) {
    assert(g_clk_vk.real_gdpa != NULL);
    PFN_vkVoidFunction real = g_clk_vk.real_gdpa(dev, name);
    if (real != NULL && (strcmp(name, "vkQueueSubmit2") == 0 || strcmp(name, "vkQueueSubmit2KHR") == 0)) {
        g_clk_vk.real_submit2 = (PFN_vkQueueSubmit2)real;
        return (PFN_vkVoidFunction)clk_vk_queue_submit2;
    }
    return real;
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL clk_vk_get_inst_proc(VkInstance inst, const char *name) {
    clk_vk_load_real();
    PFN_vkVoidFunction real = g_clk_vk.real_gipa(inst, name);
    if (inst == VK_NULL_HANDLE || real == NULL) {
        return real;
    }
    if (strcmp(name, "vkEnumerateDeviceExtensionProperties") == 0) {
        g_clk_vk.real_enum_ext = (PFN_vkEnumerateDeviceExtensionProperties)real;
        return (PFN_vkVoidFunction)clk_vk_enum_dev_ext;
    }
    if (strcmp(name, "vkGetPhysicalDeviceProperties") == 0) {
        g_clk_vk.real_props = (PFN_vkGetPhysicalDeviceProperties)real;
        return (PFN_vkVoidFunction)clk_vk_get_props;
    }
    if (strcmp(name, "vkGetPhysicalDeviceProperties2") == 0) {
        g_clk_vk.real_props2 = (PFN_vkGetPhysicalDeviceProperties2)real;
        return (PFN_vkVoidFunction)clk_vk_get_props2;
    }
    if (strcmp(name, "vkGetDeviceProcAddr") == 0) {
        g_clk_vk.real_gdpa = (PFN_vkGetDeviceProcAddr)real;
        return (PFN_vkVoidFunction)clk_vk_get_dev_proc;
    }
    if (strcmp(name, "vkQueueSubmit") == 0) {
        g_clk_vk.real_submit = (PFN_vkQueueSubmit)real;
        return (PFN_vkVoidFunction)clk_vk_queue_submit;
    }
    return real;
}

static void rm_tree_contents(const char *dir) {
    DIR *d = opendir(dir);
    if (d == NULL) {
        return;
    }
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0 ||
            strcmp(ent->d_name, ".umber-synthetic-sysfs") == 0) {
            continue;
        }
        char child[1024];
        int n = snprintf(child, sizeof child, "%s/%s", dir, ent->d_name);
        assert(n > 0 && (size_t)n < sizeof child);
        struct stat st;
        assert(lstat(child, &st) == 0);
        if (S_ISDIR(st.st_mode)) {
            rm_tree_contents(child);
            assert(rmdir(child) == 0);
        } else {
            assert(unlink(child) == 0);
        }
    }
    closedir(d);
}

static void mk_dir_p(const char *path) {
    char tmp[1024];
    int n = snprintf(tmp, sizeof tmp, "%s", path);
    assert(n > 0 && (size_t)n < sizeof tmp);
    for (char *p = tmp + 1; *p != '\0'; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0700) != 0) {
                assert(errno == EEXIST);
            }
            *p = '/';
        }
    }
    if (mkdir(tmp, 0700) != 0) {
        assert(errno == EEXIST);
    }
}

static void mk_link(const char *target, const char *link_path) {
    assert(symlink(target, link_path) == 0);
}

static void reset_synth_sysfs(void) {
    assert(access("/sys/.umber-synthetic-sysfs", F_OK) == 0);
    rm_tree_contents("/sys");
    mk_dir_p("/sys/class/drm");
    mk_dir_p("/sys/class/devfreq");
    mk_dir_p("/sys/class/kgsl");
    mk_dir_p("/sys/bus/pci/devices");
    mk_dir_p("/sys/dev/char");
    mk_dir_p("/sys/kernel/gpu");
    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.0");
    mk_dir_p("/sys/devices/pci0000:00/0000:00:03.0");
    mk_link("../../../bus/pci", "/sys/devices/pci0000:00/0000:00:02.0/subsystem");
    mk_link("../../../bus/pci", "/sys/devices/pci0000:00/0000:00:03.0/subsystem");
    mk_link("../../../devices/pci0000:00/0000:00:02.0", "/sys/bus/pci/devices/0000:00:02.0");
    mk_link("../../../devices/pci0000:00/0000:00:03.0", "/sys/bus/pci/devices/0000:00:03.0");
    write_small_text("/sys/kernel/gpu/gpu_clock", "1093000000\n");
}

static void add_drm_nodes(const char *bdf, int card_idx, int render_minor, const char *gt_freq) {
    char card_dir[256], rend_dir[256], buf[320], link[256];
    snprintf(card_dir, sizeof card_dir, "/sys/devices/pci0000:00/%s/drm/card%d", bdf, card_idx);
    snprintf(rend_dir, sizeof rend_dir, "/sys/devices/pci0000:00/%s/drm/renderD%d", bdf, render_minor);
    mk_dir_p(card_dir);
    mk_dir_p(rend_dir);

    snprintf(buf, sizeof buf, "%s/dev", card_dir);
    char devtxt[32];
    snprintf(devtxt, sizeof devtxt, "226:%d\n", card_idx);
    write_small_text(buf, devtxt);
    snprintf(buf, sizeof buf, "%s/device", card_dir);
    snprintf(link, sizeof link, "/sys/devices/pci0000:00/%s", bdf);
    mk_link(link, buf);
    snprintf(buf, sizeof buf, "%s/subsystem", card_dir);
    mk_link("/sys/class/drm", buf);
    if (gt_freq != NULL) {
        snprintf(buf, sizeof buf, "%s/gt_act_freq_mhz", card_dir);
        write_small_text(buf, gt_freq);
    }

    snprintf(buf, sizeof buf, "%s/dev", rend_dir);
    snprintf(devtxt, sizeof devtxt, "226:%d\n", render_minor);
    write_small_text(buf, devtxt);
    snprintf(buf, sizeof buf, "%s/device", rend_dir);
    mk_link(link, buf);
    snprintf(buf, sizeof buf, "%s/subsystem", rend_dir);
    mk_link("/sys/class/drm", buf);

    snprintf(buf, sizeof buf, "/sys/dev/char/226:%d", card_idx);
    mk_link(card_dir, buf);
    snprintf(buf, sizeof buf, "/sys/dev/char/226:%d", render_minor);
    mk_link(rend_dir, buf);
    snprintf(buf, sizeof buf, "/sys/class/drm/card%d", card_idx);
    mk_link(card_dir, buf);
    snprintf(buf, sizeof buf, "/sys/class/drm/renderD%d", render_minor);
    mk_link(rend_dir, buf);
}

static void assert_clock_mhz_and_cycles(const umber_autopsy_report *r, double expected_mhz) {
    assert(r->gpu_available && r->full.gpu.p50_ns > 0.0);
    assert(r->clock_available && r->paired_cycles && r->scene_cycles_available && !r->dvfs_drift);
    assert(fabs(r->gpu_clock_p50_mhz - expected_mhz) < 1e-6);
    assert(fabs(r->gpu_clock_min_mhz - expected_mhz) < 1e-6);
    assert(fabs(r->gpu_clock_max_mhz - expected_mhz) < 1e-6);
    double expected_full = r->full.gpu.p50_ns * expected_mhz / 1000.0;
    assert(fabs(r->full_gpu_cycles - expected_full) <= 0.01);
}

static void assert_clock_unavailable(const umber_autopsy_report *r, bool expect_gpu) {
    assert(r->gpu_available == expect_gpu);
    assert(r->full.cpu.p50_ns > 0.0);
    assert(!r->clock_available && !r->paired_cycles && !r->scene_cycles_available && !r->dvfs_drift);
    assert(r->gpu_clock_p50_mhz == 0.0 && r->full_gpu_cycles == 0.0 && r->scene_gpu_cycles == 0.0);
}

typedef struct clk_vk_owner {
    umber_backend *backend;
    umber *core;
    umber_target *target;
} clk_vk_owner;

static clk_vk_owner open_clk_vk_owner(const vk_clock_inject_cfg *cfg, bool cpu, bool cpu_retry, uint32_t compat) {
    char why[512] = "";
    g_clk_vk.cfg = *cfg;
    umber_vulkan_options vo = {
        .frames_in_flight = 2,
        .cpu = cpu,
        .cpu_retry = cpu_retry,
        .compat_flags = compat,
        .get_instance_proc_addr = clk_vk_get_inst_proc,
    };
    clk_vk_owner o = {0};
    o.backend = umber_vulkan_open(&vo, why, sizeof why);
    if (o.backend == NULL) {
        fprintf(stderr, "open_clk_vk_owner backend failed: %s\n", why);
        abort();
    }
    o.core = umber_open(o.backend, NULL, 0, why, sizeof why);
    o.target = umber_offscreen_target(o.backend, 64, 64, why, sizeof why);
    assert(o.core != NULL && o.target != NULL);
    return o;
}

static void close_clk_vk_owner(clk_vk_owner *o) {
    umber_target_close(o->target);
    umber_close(o->core);
    umber_backend_close(o->backend);
    memset(o, 0, sizeof *o);
}

static vk_clock_inject_cfg make_vk_endpoint_cfg(bool is_b, bool inverted_cards, uint32_t api_version) {
    int64_t card_minor = is_b ? (inverted_cards ? 0 : 1) : (inverted_cards ? 1 : 0);
    int64_t rend_minor = is_b ? (inverted_cards ? 128 : 129) : (inverted_cards ? 129 : 128);
    return (vk_clock_inject_cfg){
        .active = true,
        .device_type = is_b ? VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU : VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,
        .api_version = api_version,
        .adv_drm = TEST_HAVE_VK_DRM != 0,
        .has_primary = TEST_HAVE_VK_DRM != 0,
        .primary_major = 226,
        .primary_minor = card_minor,
        .has_render = TEST_HAVE_VK_DRM != 0,
        .render_major = 226,
        .render_minor = rend_minor,
        .adv_pci = TEST_HAVE_VK_PCI != 0,
        .pci_domain = 0,
        .pci_bus = 0,
        .pci_device = is_b ? 3u : 2u,
        .pci_function = 0,
    };
}

static void test_clock_device_proof_positive(const umber_capture *cap) {
    char why[512] = "";
    unsetenv("UMBER_AUTOPSY_GPU_CLOCK_PATH");

#if !TEST_HAVE_VK_DRM && !TEST_HAVE_VK_PCI
    reset_synth_sysfs();
    add_drm_nodes("0000:00:02.0", 0, 128, "733\n");
    vk_clock_inject_cfg no_ext_cfg = {.active = true, .device_type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU};
    clk_vk_owner on = open_clk_vk_owner(&no_ext_cfg, false, false, 0);
    umber_device_identity nid = {0};
    assert(umber_device_info(on.core, &nid) == 1 && nid.generation == 1 && nid.flags == 0);
    umber_autopsy_options nopts = {.rounds = 3, .warmup = 1, .seed = 7, .no_primitives = true, .no_elements = true};
    umber_autopsy_report nrep = {0};
    assert(umber_autopsy_run(on.core, on.target, cap, &nopts, &nrep, why, sizeof why) == 1);
    assert_clock_unavailable(&nrep, true);
    umber_autopsy_free(&nrep);
    close_clk_vk_owner(&on);
    puts("test_clock_device_proof_positive (no optional Vulkan property headers) OK");
#else
    /* 1. DRM primary+render gt_act_freq_mhz: normal order, inverted card indices + enumeration precedence,
     * separate interleaved owners, forced Vulkan 1.1, DRM render-only, and PCI BDF-only. */
    reset_synth_sysfs();
    add_drm_nodes("0000:00:02.0", 0, 128, "733\n");
    add_drm_nodes("0000:00:03.0", 1, 129, "1291\n");

    vk_clock_inject_cfg dev_a = make_vk_endpoint_cfg(false, false, 0);
    vk_clock_inject_cfg dev_b_vk11 = make_vk_endpoint_cfg(true, false, VK_API_VERSION_1_1);
    clk_vk_owner oa = open_clk_vk_owner(&dev_a, false, false, 0);
    clk_vk_owner ob = open_clk_vk_owner(&dev_b_vk11, false, false, UMBER_VULKAN_COMPAT_VK11);
    umber_device_identity ida = {0}, idb = {0};
    assert(umber_device_info(oa.core, &ida) == 1 && ida.generation == 1 && ida.kind == UMBER_DEVICE_DISCRETE_GPU);
    assert(umber_device_info(ob.core, &idb) == 1 && idb.generation == 1 && idb.kind == UMBER_DEVICE_INTEGRATED_GPU);
    umber_autopsy_slot slots[2] = {
        {.core = oa.core,
         .target = oa.target,
         .options = {.rounds = 3,
                     .warmup = 1,
                     .seed = 7,
                     .no_primitives = true,
                     .no_elements = true,
                     .profile_name = "devA-vk13"}},
        {.core = ob.core,
         .target = ob.target,
         .options = {.rounds = 3,
                     .warmup = 1,
                     .seed = 7,
                     .no_primitives = true,
                     .no_elements = true,
                     .profile_name = "devB-vk11"}},
    };
    umber_autopsy_report reps[2] = {0};
    assert(umber_autopsy_run_interleaved(slots, 2, cap, reps, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&reps[0], 733.0);
    assert_clock_mhz_and_cycles(&reps[1], 1291.0);
    umber_autopsy_free(&reps[0]);
    umber_autopsy_free(&reps[1]);
    close_clk_vk_owner(&oa);
    close_clk_vk_owner(&ob);

    /* Invert card indices so 1291 MHz (0000:00:03.0) is card0/226:0 (first in enumeration) and 733 MHz is card1. */
    reset_synth_sysfs();
    add_drm_nodes("0000:00:03.0", 0, 128, "1291\n");
    add_drm_nodes("0000:00:02.0", 1, 129, "733\n");

    vk_clock_inject_cfg inv_a = make_vk_endpoint_cfg(false, true, 0);
    vk_clock_inject_cfg inv_b = make_vk_endpoint_cfg(true, true, VK_API_VERSION_1_1);
    oa = open_clk_vk_owner(&inv_a, false, false, 0);
    ob = open_clk_vk_owner(&inv_b, false, false, UMBER_VULKAN_COMPAT_VK11);
    slots[0].core = oa.core;
    slots[0].target = oa.target;
    slots[1].core = ob.core;
    slots[1].target = ob.target;
    assert(umber_autopsy_run_interleaved(slots, 2, cap, reps, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&reps[0], 733.0);
    assert_clock_mhz_and_cycles(&reps[1], 1291.0);
    umber_autopsy_free(&reps[0]);
    umber_autopsy_free(&reps[1]);
    close_clk_vk_owner(&oa);
    close_clk_vk_owner(&ob);

#if TEST_HAVE_VK_DRM && TEST_HAVE_VK_PCI
    /* DRM render-only (no primary) and PCI BDF-only (no DRM extension) under inverted card indices. */
    vk_clock_inject_cfg render_only_a = {
        .active = true,
        .device_type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,
        .adv_drm = true,
        .has_primary = false,
        .has_render = true,
        .render_major = 226,
        .render_minor = 129,
    };
    vk_clock_inject_cfg pci_only_a = {
        .active = true,
        .device_type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,
        .adv_pci = true,
        .pci_domain = 0,
        .pci_bus = 0,
        .pci_device = 2,
        .pci_function = 0,
    };
    oa = open_clk_vk_owner(&render_only_a, false, false, 0);
    ob = open_clk_vk_owner(&pci_only_a, false, false, UMBER_VULKAN_COMPAT_VK11);
    slots[0].core = oa.core;
    slots[0].target = oa.target;
    slots[1].core = ob.core;
    slots[1].target = ob.target;
    assert(umber_autopsy_run_interleaved(slots, 2, cap, reps, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&reps[0], 733.0);
    assert_clock_mhz_and_cycles(&reps[1], 733.0);
    umber_autopsy_free(&reps[0]);
    umber_autopsy_free(&reps[1]);
    close_clk_vk_owner(&oa);
    close_clk_vk_owner(&ob);
#elif TEST_HAVE_VK_DRM
    vk_clock_inject_cfg render_only_a = {
        .active = true,
        .device_type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,
        .adv_drm = true,
        .has_primary = false,
        .has_render = true,
        .render_major = 226,
        .render_minor = 129,
    };
    oa = open_clk_vk_owner(&render_only_a, false, false, 0);
    umber_autopsy_options ropts = {.rounds = 3, .warmup = 1, .seed = 7, .no_primitives = true, .no_elements = true};
    umber_autopsy_report rrep = {0};
    assert(umber_autopsy_run(oa.core, oa.target, cap, &ropts, &rrep, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&rrep, 733.0);
    umber_autopsy_free(&rrep);
    close_clk_vk_owner(&oa);
#endif

    /* 2. pp_dpm_sclk resolver family (inverted card order). */
    reset_synth_sysfs();
    add_drm_nodes("0000:00:03.0", 0, 128, NULL);
    add_drm_nodes("0000:00:02.0", 1, 129, NULL);
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/pp_dpm_sclk", "0: 300Mhz \n1: 733Mhz *\n");
    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/pp_dpm_sclk", "0: 500Mhz \n1: 1291Mhz *\n");
    oa = open_clk_vk_owner(&inv_a, false, false, 0);
    ob = open_clk_vk_owner(&inv_b, false, false, 0);
    slots[0].core = oa.core;
    slots[0].target = oa.target;
    slots[1].core = ob.core;
    slots[1].target = ob.target;
    assert(umber_autopsy_run_interleaved(slots, 2, cap, reps, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&reps[0], 733.0);
    assert_clock_mhz_and_cycles(&reps[1], 1291.0);
    umber_autopsy_free(&reps[0]);
    umber_autopsy_free(&reps[1]);
    close_clk_vk_owner(&oa);
    close_clk_vk_owner(&ob);

    /* 3. devfreq resolver family: name-matched unrelated and common-parent entries are ignored;
     * exact topology link to gpu_dev wins. */
    reset_synth_sysfs();
    add_drm_nodes("0000:00:03.0", 0, 128, NULL);
    add_drm_nodes("0000:00:02.0", 1, 129, NULL);
    mk_dir_p("/sys/devices/pci0000:00/0000:00:03.0/devfreq/0000-gpu");
    mk_link("/sys/devices/pci0000:00/0000:00:03.0", "/sys/devices/pci0000:00/0000:00:03.0/devfreq/0000-gpu/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/devfreq/0000-gpu/cur_freq", "1291000000\n");
    mk_link("/sys/devices/pci0000:00/0000:00:03.0/devfreq/0000-gpu", "/sys/class/devfreq/0000-gpu");

    mk_dir_p("/sys/devices/pci0000:00/devfreq/0001-gpu-parent");
    mk_link("/sys/devices/pci0000:00", "/sys/devices/pci0000:00/devfreq/0001-gpu-parent/device");
    write_small_text("/sys/devices/pci0000:00/devfreq/0001-gpu-parent/cur_freq", "999000000\n");
    mk_link("/sys/devices/pci0000:00/devfreq/0001-gpu-parent", "/sys/class/devfreq/0001-gpu-parent");

    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.0/devfreq/zzz-target");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0", "/sys/devices/pci0000:00/0000:00:02.0/devfreq/zzz-target/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/devfreq/zzz-target/cur_freq", "733000000\n");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0/devfreq/zzz-target", "/sys/class/devfreq/zzz-target");

    oa = open_clk_vk_owner(&inv_a, false, false, 0);
    ob = open_clk_vk_owner(&inv_b, false, false, 0);
    slots[0].core = oa.core;
    slots[0].target = oa.target;
    slots[1].core = ob.core;
    slots[1].target = ob.target;
    assert(umber_autopsy_run_interleaved(slots, 2, cap, reps, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&reps[0], 733.0);
    assert_clock_mhz_and_cycles(&reps[1], 1291.0);
    umber_autopsy_free(&reps[0]);
    umber_autopsy_free(&reps[1]);
    close_clk_vk_owner(&oa);
    close_clk_vk_owner(&ob);

    /* 4. KGSL resolver family: devfreq/cur_freq (including deduplicated /sys/class/devfreq alias) and gpuclk. */
    reset_synth_sysfs();
    add_drm_nodes("0000:00:03.0", 0, 128, NULL);
    add_drm_nodes("0000:00:02.0", 1, 129, NULL);
    mk_dir_p("/sys/devices/pci0000:00/0000:00:03.0/kgsl/kgsl-3d0/devfreq");
    mk_link("/sys/devices/pci0000:00/0000:00:03.0", "/sys/devices/pci0000:00/0000:00:03.0/kgsl/kgsl-3d0/device");
    mk_link("/sys/devices/pci0000:00/0000:00:03.0",
            "/sys/devices/pci0000:00/0000:00:03.0/kgsl/kgsl-3d0/devfreq/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/kgsl/kgsl-3d0/devfreq/cur_freq", "1291000000\n");
    mk_link("/sys/devices/pci0000:00/0000:00:03.0/kgsl/kgsl-3d0", "/sys/class/kgsl/kgsl-3d0");

    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.0/kgsl/kgsl-3d1/devfreq");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0", "/sys/devices/pci0000:00/0000:00:02.0/kgsl/kgsl-3d1/device");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0",
            "/sys/devices/pci0000:00/0000:00:02.0/kgsl/kgsl-3d1/devfreq/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/kgsl/kgsl-3d1/devfreq/cur_freq", "733000000\n");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0/kgsl/kgsl-3d1", "/sys/class/kgsl/kgsl-3d1");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0/kgsl/kgsl-3d1/devfreq", "/sys/class/devfreq/kgsl-alias");

    oa = open_clk_vk_owner(&inv_a, false, false, 0);
    ob = open_clk_vk_owner(&inv_b, false, false, 0);
    slots[0].core = oa.core;
    slots[0].target = oa.target;
    slots[1].core = ob.core;
    slots[1].target = ob.target;
    assert(umber_autopsy_run_interleaved(slots, 2, cap, reps, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&reps[0], 733.0);
    assert_clock_mhz_and_cycles(&reps[1], 1291.0);
    umber_autopsy_free(&reps[0]);
    umber_autopsy_free(&reps[1]);

    /* KGSL gpuclk fallback on matched KGSL endpoint when devfreq/cur_freq is absent. */
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/kgsl/kgsl-3d1/devfreq/cur_freq") == 0);
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/kgsl/kgsl-3d1/gpuclk", "733000000\n");
    umber_autopsy_report kgsl_rep = {0};
    umber_autopsy_options opts = {.rounds = 3, .warmup = 1, .seed = 7, .no_primitives = true, .no_elements = true};
    assert(umber_autopsy_run(oa.core, oa.target, cap, &opts, &kgsl_rep, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&kgsl_rep, 733.0);
    umber_autopsy_free(&kgsl_rep);
    close_clk_vk_owner(&oa);
    close_clk_vk_owner(&ob);
    puts("test_clock_device_proof_positive OK");
#endif
}

static void test_clock_device_proof_refusals_and_overrides(const umber_capture *cap, const char *dir) {
    char why[512] = "";
    unsetenv("UMBER_AUTOPSY_GPU_CLOCK_PATH");
    umber_autopsy_options opts = {.rounds = 3, .warmup = 1, .seed = 7, .no_primitives = true, .no_elements = true};

    /* 1. CPU renderer (even if DRM/PCI props were advertised) and unidentifiable GPU stay unavailable
     * despite readable DRM, devfreq, KGSL and global clocks. */
    reset_synth_sysfs();
    add_drm_nodes("0000:00:02.0", 0, 128, "733\n");
    add_drm_nodes("0000:00:03.0", 1, 129, "1291\n");
    vk_clock_inject_cfg cpu_with_ids = {
        .active = true,
        .device_type = VK_PHYSICAL_DEVICE_TYPE_CPU,
        .adv_drm = TEST_HAVE_VK_DRM != 0,
        .has_primary = true,
        .primary_major = 226,
        .primary_minor = 0,
        .adv_pci = TEST_HAVE_VK_PCI != 0,
        .pci_domain = 0,
        .pci_bus = 0,
        .pci_device = 2,
        .pci_function = 0,
    };
    vk_clock_inject_cfg unid_gpu = {
        .active = true,
        .device_type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,
    };
    clk_vk_owner o = open_clk_vk_owner(&cpu_with_ids, true, false, 0);
    umber_autopsy_report r = {0};
    assert(umber_autopsy_run(o.core, o.target, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);
    close_clk_vk_owner(&o);

    o = open_clk_vk_owner(&unid_gpu, false, false, 0);
    assert(umber_autopsy_run(o.core, o.target, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);
    close_clk_vk_owner(&o);

#if TEST_HAVE_VK_DRM && TEST_HAVE_VK_PCI
    /* 2. Conflicting DRM vs PCI identity -> unavailable. */
    vk_clock_inject_cfg conflict = {
        .active = true,
        .device_type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,
        .adv_drm = true,
        .has_primary = true,
        .primary_major = 226,
        .primary_minor = 0,
        .adv_pci = true,
        .pci_domain = 0,
        .pci_bus = 0,
        .pci_device = 3,
        .pci_function = 0,
    };
    o = open_clk_vk_owner(&conflict, false, false, 0);
    assert(umber_autopsy_run(o.core, o.target, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);
    close_clk_vk_owner(&o);
#endif

    /* 3. Only global clock + common bus parent devfreq + malformed matched clock -> unavailable. */
    reset_synth_sysfs();
    add_drm_nodes("0000:00:02.0", 0, 128, "malformed\n");
    add_drm_nodes("0000:00:03.0", 1, 129, "1291\n");
    mk_dir_p("/sys/devices/pci0000:00/devfreq/parent-gpu");
    mk_link("/sys/devices/pci0000:00", "/sys/devices/pci0000:00/devfreq/parent-gpu/device");
    write_small_text("/sys/devices/pci0000:00/devfreq/parent-gpu/cur_freq", "947000000\n");
    mk_link("/sys/devices/pci0000:00/devfreq/parent-gpu", "/sys/class/devfreq/parent-gpu");
    vk_clock_inject_cfg dev_a = make_vk_endpoint_cfg(false, false, 0);
    o = open_clk_vk_owner(&dev_a, false, false, 0);
    assert(umber_autopsy_run(o.core, o.target, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* 4. Ambiguous topology: two distinct devfreq instances or two distinct DRM cards on the same gpu_dev. */
    reset_synth_sysfs();
    add_drm_nodes("0000:00:02.0", 0, 128, NULL);
    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.0/devfreq/df0");
    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.0/devfreq/df1");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0", "/sys/devices/pci0000:00/0000:00:02.0/devfreq/df0/device");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0", "/sys/devices/pci0000:00/0000:00:02.0/devfreq/df1/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/devfreq/df0/cur_freq", "733000000\n");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/devfreq/df1/cur_freq", "1291000000\n");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0/devfreq/df0", "/sys/class/devfreq/df0");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0/devfreq/df1", "/sys/class/devfreq/df1");
    assert(umber_autopsy_run(o.core, o.target, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

#if TEST_HAVE_VK_PCI
    reset_synth_sysfs();
    add_drm_nodes("0000:00:02.0", 0, 128, "733\n");
    add_drm_nodes("0000:00:02.0", 1, 129, "1291\n");
    vk_clock_inject_cfg pci_ambig = {
        .active = true,
        .device_type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,
        .adv_pci = true,
        .pci_domain = 0,
        .pci_bus = 0,
        .pci_device = 2,
        .pci_function = 0,
    };
    clk_vk_owner o_amb = open_clk_vk_owner(&pci_ambig, false, false, 0);
    assert(umber_autopsy_run(o_amb.core, o_amb.target, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);
    close_clk_vk_owner(&o_amb);
#endif

    /* Device-less core and NULL core return unavailable from umber_device_info. */
    umber_device_identity none_id = {.generation = 99};
    assert(umber_device_info(NULL, &none_id) == 0 && none_id.generation == 0);
    umber *headless = umber_open(NULL, NULL, 0, why, sizeof why);
    assert(headless != NULL);
    none_id.generation = 77;
    assert(umber_device_info(headless, &none_id) == 0 && none_id.generation == 0);
    umber_close(headless);

    /* 5. Explicit override precedence, empty string fallback, malformed explicit refusal, standalone sampler. */
    reset_synth_sysfs();
    add_drm_nodes("0000:00:02.0", 0, 128, "733\n");
    char opt_clk[512], env_clk[512], bad_clk[512], prefix_clk[512];
    snprintf(opt_clk, sizeof opt_clk, "%s/clk_opt.txt", dir);
    snprintf(env_clk, sizeof env_clk, "%s/clk_env.txt", dir);
    snprintf(bad_clk, sizeof bad_clk, "%s/clk_bad.txt", dir);
    snprintf(prefix_clk, sizeof prefix_clk, "%s/clk_prefix.txt", dir);
    write_small_text(opt_clk, "551000000\n");
    write_small_text(env_clk, "883000000\n");
    write_small_text(bad_clk, "not-a-clock\n");
    write_small_text(prefix_clk, "551000000 garbage\n");

    assert(setenv("UMBER_AUTOPSY_GPU_CLOCK_PATH", env_clk, 1) == 0);
    umber_autopsy_options o_exp = opts;
    o_exp.gpu_clock_path = opt_clk;
    assert(umber_autopsy_run(o.core, o.target, cap, &o_exp, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 551.0);
    umber_autopsy_free(&r);

    o_exp.gpu_clock_path = "";
    assert(umber_autopsy_run(o.core, o.target, cap, &o_exp, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 883.0);
    umber_autopsy_free(&r);

    assert(setenv("UMBER_AUTOPSY_GPU_CLOCK_PATH", "", 1) == 0);
    assert(umber_autopsy_run(o.core, o.target, cap, &o_exp, &r, why, sizeof why) == 1);
#if TEST_HAVE_VK_DRM || TEST_HAVE_VK_PCI
    assert_clock_mhz_and_cycles(&r, 733.0);
#else
    assert_clock_unavailable(&r, true);
#endif
    umber_autopsy_free(&r);

    o_exp.gpu_clock_path = bad_clk;
    assert(umber_autopsy_run(o.core, o.target, cap, &o_exp, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    o_exp.gpu_clock_path = prefix_clk;
    assert(umber_autopsy_run(o.core, o.target, cap, &o_exp, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* Documented explicit unit-qualified scalars and DPM, plus malformed DPM rejection. */
    write_small_text(opt_clk, "551 MHz\n");
    o_exp.gpu_clock_path = opt_clk;
    assert(umber_autopsy_run(o.core, o.target, cap, &o_exp, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 551.0);
    umber_autopsy_free(&r);

    write_small_text(opt_clk, "551000 kHz\n");
    assert(umber_autopsy_run(o.core, o.target, cap, &o_exp, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 551.0);
    umber_autopsy_free(&r);

    write_small_text(opt_clk, "551000000 Hz\n");
    assert(umber_autopsy_run(o.core, o.target, cap, &o_exp, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 551.0);
    umber_autopsy_free(&r);

    write_small_text(opt_clk, "0: 300Mhz \n1: 733Mhz *\n");
    assert(umber_autopsy_run(o.core, o.target, cap, &o_exp, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 733.0);
    umber_autopsy_free(&r);

    static const char *const BAD_EXPLICIT[] = {
        "551 MHz trailing\n",         "0: 300Mhz \n1: 733Mhz * garbage\n",
        "0: 300Mhz *\n1: 733Mhz *\n", "0: 300Mhz \n1: 733Mhz \n",
        "0: bad\n1: 733Mhz *\n",
    };
    for (size_t i = 0; i < sizeof BAD_EXPLICIT / sizeof *BAD_EXPLICIT; i++) {
        write_small_text(bad_clk, BAD_EXPLICIT[i]);
        o_exp.gpu_clock_path = bad_clk;
        assert(umber_autopsy_run(o.core, o.target, cap, &o_exp, &r, why, sizeof why) == 1);
        assert_clock_unavailable(&r, true);
        umber_autopsy_free(&r);
    }

    /* Standalone device-less sampler keeps legacy unscoped and numeric-prefix compatibility. */
    unsetenv("UMBER_AUTOPSY_GPU_CLOCK_PATH");
    assert(fabs(umber_autopsy_sample_gpu_mhz(NULL) - 1093.0) < 1e-6);
    assert(fabs(umber_autopsy_sample_gpu_mhz(prefix_clk) - 551.0) < 1e-6);
    close_clk_vk_owner(&o);
    puts("test_clock_device_proof_refusals_and_overrides OK");
}

static void setup_two_endpoints(void) {
    reset_synth_sysfs();
    add_drm_nodes("0000:00:02.0", 0, 128, NULL);
    add_drm_nodes("0000:00:03.0", 1, 129, NULL);
}

static void hook_replace_drm_leaf_foreign(void *ctx) {
    (void)ctx;
    const char *a = "/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz";
    const char *b = "/sys/devices/pci0000:00/0000:00:03.0/drm/card1/gt_act_freq_mhz";
    assert(unlink(a) == 0);
    mk_link(b, a);
}

static void hook_replace_kgsl_devfreq_foreign(void *ctx) {
    (void)ctx;
    const char *a_df = "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq";
    const char *b_df = "/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/devfreq";
    rm_tree_contents(a_df);
    assert(rmdir(a_df) == 0);
    mk_link(b_df, a_df);
}

static void hook_repoint_devfreq_device(void *ctx) {
    (void)ctx;
    const char *dev_link = "/sys/devices/pci0000:00/0000:00:02.0/devfreq/a/device";
    assert(unlink(dev_link) == 0);
    mk_link("/sys/devices/pci0000:00/0000:00:03.0", dev_link);
}

static void hook_replace_clock(void *ctx) {
    const char *path = ctx;
    assert(unlink(path) == 0);
    write_small_text(path, "1291\n");
}

static void hook_write_malformed_clock(void *ctx) {
    const char *path = (const char *)ctx;
    write_small_text(path, "733 garbage\n");
}

static void test_clock_device_proof_ownership_and_parsing(const umber_capture *cap, const char *dir) {
    char why[512] = "";
    unsetenv("UMBER_AUTOPSY_GPU_CLOCK_PATH");
    const char *gpu_a = "/sys/devices/pci0000:00/0000:00:02.0";
    const char *gpu_b = "/sys/devices/pci0000:00/0000:00:03.0";
    const char *a_card = "/sys/devices/pci0000:00/0000:00:02.0/drm/card0";
    const char *b_card = "/sys/devices/pci0000:00/0000:00:03.0/drm/card1";
    const char *a_df = "/sys/devices/pci0000:00/0000:00:02.0/devfreq/a";
    const char *b_df = "/sys/devices/pci0000:00/0000:00:03.0/devfreq/b";
    const char *a_kgsl = "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a";
    const char *b_kgsl = "/sys/devices/pci0000:00/0000:00:03.0/kgsl/b";
    umber_autopsy_options opts = {.rounds = 3, .warmup = 1, .seed = 7, .no_primitives = true, .no_elements = true};
    umber_autopsy_report r = {0};

#if TEST_HAVE_VK_DRM || TEST_HAVE_VK_PCI
    vk_clock_inject_cfg dev_a = make_vk_endpoint_cfg(false, false, 0);
    clk_vk_owner oa = open_clk_vk_owner(&dev_a, false, false, 0);
    umber *core_a = oa.core;
    umber_target *target_a = oa.target;
#else
    mock_backend *ma = calloc(1, sizeof *ma);
    assert(ma != NULL);
    ma->base.ops = &MOCK_OPS;
    ma->gpu_timed = true;
    ma->has_identity = true;
    ma->identity = (umber_device_identity){
        .generation = 1,
        .kind = UMBER_DEVICE_DISCRETE_GPU,
        .flags = UMBER_DEVICE_ID_DRM_PRIMARY | UMBER_DEVICE_ID_PCI_BDF,
        .drm_primary_major = 226,
        .drm_primary_minor = 0,
        .pci_device = 2,
    };
    umber *core_a = umber_open(&ma->base, NULL, 0, why, sizeof why);
    umber_target *target_a = umber_offscreen_target(&ma->base, 64, 64, why, sizeof why);
    assert(core_a != NULL && target_a != NULL);
#endif

    /* 1. DRM: local control, foreign leaf, component-boundary prefix, foreign bounce, legitimate same-owner alias. */
    setup_two_endpoints();
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz", "733\n");
    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/drm/card1/gt_act_freq_mhz", "1291\n");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 733.0);
    umber_autopsy_free(&r);

    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz") == 0);
    mk_link("/sys/devices/pci0000:00/0000:00:03.0/drm/card1/gt_act_freq_mhz",
            "/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* Component-boundary prefix attack: card0_other shares prefix ".../drm/card0". */
    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.0/drm/card0_other");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/drm/card0_other/gt_act_freq_mhz", "1291\n");
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz") == 0);
    mk_link("../card0_other/gt_act_freq_mhz", "/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* Intermediate symlink leaving owner (bouncing through foreign card1 back into card0) must be rejected. */
    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt0");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt0/act_freq_mhz", "733\n");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt0/act_freq_mhz",
            "/sys/devices/pci0000:00/0000:00:03.0/drm/card1/bounce_freq");
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz") == 0);
    mk_link("/sys/devices/pci0000:00/0000:00:03.0/drm/card1/bounce_freq",
            "/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* Legitimate same-owner symlink (direct and via matched class alias /sys/class/drm/card0) stays valid. */
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz") == 0);
    mk_link("/sys/class/drm/card0/gt0/act_freq_mhz", "/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 733.0);
    umber_autopsy_free(&r);

    /* DRM malformed numeric prefix with trailing garbage -> unavailable. */
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz") == 0);
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz", "733 garbage\n");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* 2. AMD pp_dpm_sclk: foreign leaf, component-boundary prefix, and malformed DPM rows. */
    setup_two_endpoints();
    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/pp_dpm_sclk", "0: 300Mhz \n1: 1291Mhz *\n");
    mk_link("/sys/devices/pci0000:00/0000:00:03.0/pp_dpm_sclk", "/sys/devices/pci0000:00/0000:00:02.0/pp_dpm_sclk");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.00");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.00/pp_dpm_sclk", "0: 300Mhz \n1: 1291Mhz *\n");
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/pp_dpm_sclk") == 0);
    mk_link("../0000:00:02.00/pp_dpm_sclk", "/sys/devices/pci0000:00/0000:00:02.0/pp_dpm_sclk");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/pp_dpm_sclk") == 0);
    static const char *const BAD_DPM[] = {
        "0: 300Mhz \n1: 733Mhz * garbage\n",
        "0: bad\n1: 733Mhz *\n",
        "0: 300Mhz *\n1: 733Mhz *\n",
        "0: 300Mhz \n1: 733Mhz \n",
    };
    for (size_t i = 0; i < sizeof BAD_DPM / sizeof *BAD_DPM; i++) {
        write_small_text("/sys/devices/pci0000:00/0000:00:02.0/pp_dpm_sclk", BAD_DPM[i]);
        assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
        assert_clock_unavailable(&r, true);
        umber_autopsy_free(&r);
    }

    /* 3. devfreq: foreign leaf rejected; duplicate class aliases to the same proven file preserved. */
    setup_two_endpoints();
    mk_dir_p(a_df);
    mk_dir_p(b_df);
    mk_link(a_df, "/sys/class/devfreq/a");
    mk_link(a_df, "/sys/class/devfreq/a-alias");
    mk_link(gpu_a, "/sys/devices/pci0000:00/0000:00:02.0/devfreq/a/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/devfreq/b/cur_freq", "1291000000\n");
    mk_link("/sys/devices/pci0000:00/0000:00:03.0/devfreq/b/cur_freq",
            "/sys/devices/pci0000:00/0000:00:02.0/devfreq/a/cur_freq");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/devfreq/a/cur_freq") == 0);
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/devfreq/a/cur_freq", "733000000\n");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 733.0);
    umber_autopsy_free(&r);

    /* 4. KGSL: foreign nested devfreq dir, foreign cur_freq leaf, foreign bounce dir, foreign gpuclk,
     * malformed/inaccessible preferred devfreq/cur_freq (must NOT fall back to gpuclk),
     * legitimate class-aliased devfreq, and absent devfreq fallback to gpuclk. */
    setup_two_endpoints();
    mk_dir_p(a_kgsl);
    mk_dir_p("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/devfreq");
    mk_link(a_kgsl, "/sys/class/kgsl/a");
    mk_link(gpu_a, "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/devfreq/cur_freq", "1291000000\n");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/gpuclk", "733000000\n");
    mk_link("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/devfreq",
            "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* KGSL foreign bounce dir back into a_kgsl must be rejected. */
    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/real_df");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/real_df/cur_freq", "733000000\n");
    mk_link("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/real_df",
            "/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/bounce_df");
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq") == 0);
    mk_link("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/bounce_df",
            "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* KGSL legitimate class-aliased devfreq (device link matches gpu_a) + deduplication with /sys/class/devfreq. */
    mk_dir_p(a_df);
    mk_link(gpu_a, "/sys/devices/pci0000:00/0000:00:02.0/devfreq/a/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/devfreq/a/cur_freq", "733000000\n");
    mk_link(a_df, "/sys/class/devfreq/a");
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq") == 0);
    mk_link("/sys/class/devfreq/a", "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 733.0);
    umber_autopsy_free(&r);

    /* KGSL existing malformed/inaccessible preferred devfreq/cur_freq must NOT fall back to gpuclk. */
    setup_two_endpoints();
    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq");
    mk_dir_p("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/devfreq");
    mk_link(a_kgsl, "/sys/class/kgsl/a");
    mk_link(gpu_a, "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/gpuclk", "733000000\n");
    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/devfreq/cur_freq", "1291000000\n");

    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq", "bad clock\n");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq", "733000000 garbage\n");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* Foreign cur_freq leaf inside matched KGSL devfreq must NOT accept foreign clock or fall back to gpuclk. */
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq") == 0);
    mk_link("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/devfreq/cur_freq",
            "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* Dangling symlink preferred cur_freq must NOT fall back to gpuclk. */
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq") == 0);
    mk_link("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/nonexistent",
            "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

    /* Inaccessible (chmod 0000) preferred cur_freq must NOT fall back to gpuclk (when non-root). */
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq") == 0);
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq", "733000000\n");
    if (geteuid() != 0) {
        assert(chmod("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq", 0) == 0);
        assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
        assert_clock_unavailable(&r, true);
        umber_autopsy_free(&r);
        assert(chmod("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq", 0600) == 0);
    }

    /* Removing devfreq completely allows valid gpuclk fallback, while foreign gpuclk is rejected. */
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq") == 0);
    assert(rmdir("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq") == 0);
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_mhz_and_cycles(&r, 733.0);
    umber_autopsy_free(&r);

    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/gpuclk", "1291000000\n");
    assert(unlink("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/gpuclk") == 0);
    mk_link("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/gpuclk", "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/gpuclk");
    assert(umber_autopsy_run(core_a, target_a, cap, &opts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);

#if TEST_HAVE_VK_DRM || TEST_HAVE_VK_PCI
    close_clk_vk_owner(&oa);
#else
    umber_target_close(target_a);
    umber_close(core_a);
    umber_backend_close(&ma->base);
#endif
    (void)gpu_b;
    (void)a_card;
    (void)b_card;
    (void)b_kgsl;

    /* 5. Mid-run source replacement and mid-run malformed readings (interleaved + single-slot):
     * invalidates clock/cycles/drift for affected slot while preserving timing and unaffected slot. */
    mock_backend *m0 = calloc(1, sizeof *m0);
    mock_backend *m1 = calloc(1, sizeof *m1);
    assert(m0 != NULL && m1 != NULL);
    m0->base.ops = &MOCK_OPS;
    m1->base.ops = &MOCK_OPS;
    m0->gpu_timed = true;
    m1->gpu_timed = true;
    m0->has_identity = true;
    m1->has_identity = true;
    m0->identity = (umber_device_identity){
        .generation = 1,
        .kind = UMBER_DEVICE_DISCRETE_GPU,
        .flags = UMBER_DEVICE_ID_DRM_PRIMARY | UMBER_DEVICE_ID_PCI_BDF,
        .drm_primary_major = 226,
        .drm_primary_minor = 0,
        .pci_device = 2,
    };
    m1->identity = (umber_device_identity){
        .generation = 1,
        .kind = UMBER_DEVICE_DISCRETE_GPU,
        .flags = UMBER_DEVICE_ID_DRM_PRIMARY | UMBER_DEVICE_ID_PCI_BDF,
        .drm_primary_major = 226,
        .drm_primary_minor = 1,
        .pci_device = 3,
    };
    umber *g0 = umber_open(&m0->base, NULL, 0, why, sizeof why);
    umber_target *t0 = umber_offscreen_target(&m0->base, 64, 64, why, sizeof why);
    umber *g1 = umber_open(&m1->base, NULL, 0, why, sizeof why);
    umber_target *t1 = umber_offscreen_target(&m1->base, 64, 64, why, sizeof why);
    assert(g0 != NULL && t0 != NULL && g1 != NULL && t1 != NULL);
    m0->watch_target = t0;
    umber_autopsy_options mopts = {
        .rounds = 3, .warmup = 0, .warmup_disabled = true, .seed = 7, .no_primitives = true, .no_elements = true};

    /* 5a. Mid-run DRM leaf replacement to foreign endpoint during interleaved run. */
    setup_two_endpoints();
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz", "733\n");
    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/drm/card1/gt_act_freq_mhz", "1291\n");
    m0->watch_frame_calls = 0;
    m0->midrun_hook = hook_replace_drm_leaf_foreign;
    m0->midrun_ctx = NULL;
    m0->midrun_at_frame = 3;
    umber_autopsy_slot mslots[2] = {
        {.core = g0, .target = t0, .options = mopts},
        {.core = g1, .target = t1, .options = mopts},
    };
    umber_autopsy_report mreps[2] = {0};
    assert(umber_autopsy_run_interleaved(mslots, 2, cap, mreps, why, sizeof why) == 1);
    assert(m0->midrun_hook == NULL);
    assert_clock_unavailable(&mreps[0], true);
    assert(mreps[0].full.gpu.p50_ns > 0.0);
    assert_clock_mhz_and_cycles(&mreps[1], 1291.0);
    umber_autopsy_free(&mreps[0]);
    umber_autopsy_free(&mreps[1]);

    /* 5b. Mid-run KGSL devfreq directory replacement to foreign endpoint. */
    setup_two_endpoints();
    mk_dir_p("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq");
    mk_dir_p("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/devfreq");
    mk_link(a_kgsl, "/sys/class/kgsl/a");
    mk_link(gpu_a, "/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/kgsl/a/devfreq/cur_freq", "733000000\n");
    write_small_text("/sys/devices/pci0000:00/0000:00:03.0/kgsl/b/devfreq/cur_freq", "1291000000\n");
    m0->watch_frame_calls = 0;
    m0->midrun_hook = hook_replace_kgsl_devfreq_foreign;
    m0->midrun_ctx = NULL;
    m0->midrun_at_frame = 3;
    assert(umber_autopsy_run(g0, t0, cap, &mopts, &r, why, sizeof why) == 1);
    assert(m0->midrun_hook == NULL);
    assert_clock_unavailable(&r, true);
    assert(r.full.gpu.p50_ns > 0.0);
    umber_autopsy_free(&r);

    /* 5c. Mid-run devfreq device link repointed to foreign endpoint. */
    setup_two_endpoints();
    mk_dir_p(a_df);
    mk_link(a_df, "/sys/class/devfreq/a");
    mk_link(gpu_a, "/sys/devices/pci0000:00/0000:00:02.0/devfreq/a/device");
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/devfreq/a/cur_freq", "733000000\n");
    m0->watch_frame_calls = 0;
    m0->midrun_hook = hook_repoint_devfreq_device;
    m0->midrun_ctx = NULL;
    m0->midrun_at_frame = 3;
    assert(umber_autopsy_run(g0, t0, cap, &mopts, &r, why, sizeof why) == 1);
    assert(m0->midrun_hook == NULL);
    assert_clock_unavailable(&r, true);
    assert(r.full.gpu.p50_ns > 0.0);
    umber_autopsy_free(&r);

    /* 5d. Mid-run malformed automatic clock content -> invalidated, timing preserved. */
    setup_two_endpoints();
    const char *a_gt = "/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz";
    write_small_text(a_gt, "733\n");
    m0->watch_frame_calls = 0;
    m0->midrun_hook = hook_write_malformed_clock;
    m0->midrun_ctx = (void *)a_gt;
    m0->midrun_at_frame = 3;
    assert(umber_autopsy_run(g0, t0, cap, &mopts, &r, why, sizeof why) == 1);
    assert(m0->midrun_hook == NULL);
    assert_clock_unavailable(&r, true);
    assert(r.full.gpu.p50_ns > 0.0);
    umber_autopsy_free(&r);

    /* Replacing a readable file at its original path must not mix samples. */
    setup_two_endpoints();
    write_small_text(a_gt, "733\n");
    m0->watch_frame_calls = 0;
    m0->midrun_hook = hook_replace_clock;
    m0->midrun_ctx = (void *)a_gt;
    m0->midrun_at_frame = 3;
    assert(umber_autopsy_run(g0, t0, cap, &mopts, &r, why, sizeof why) == 1);
    assert(m0->midrun_hook == NULL);
    assert_clock_unavailable(&r, true);
    assert(r.full.gpu.p50_ns > 0.0);
    umber_autopsy_free(&r);

    /* 5e. Mid-run malformed explicit clock content -> clock/cycles/drift unavailable, timing preserved. */
    char mid_exp[512];
    snprintf(mid_exp, sizeof mid_exp, "%s/mid_exp.txt", dir);
    write_small_text(mid_exp, "551000000\n");
    umber_autopsy_options eopts = mopts;
    eopts.gpu_clock_path = mid_exp;
    m0->watch_frame_calls = 0;
    m0->midrun_hook = hook_write_malformed_clock;
    m0->midrun_ctx = mid_exp;
    m0->midrun_at_frame = 3;
    assert(umber_autopsy_run(g0, t0, cap, &eopts, &r, why, sizeof why) == 1);
    assert(m0->midrun_hook == NULL);
    assert_clock_unavailable(&r, true);
    assert(r.full.gpu.p50_ns > 0.0);
    umber_autopsy_free(&r);

    umber_target_close(t0);
    umber_close(g0);
    umber_backend_close(&m0->base);
    umber_target_close(t1);
    umber_close(g1);
    umber_backend_close(&m1->base);
    puts("test_clock_device_proof_ownership_and_parsing OK");
}

static void test_clock_device_proof_midrun_and_recovery(const umber_capture *cap, const char *dir) {
    char why[512] = "";
    unsetenv("UMBER_AUTOPSY_GPU_CLOCK_PATH");
    reset_synth_sysfs();
    add_drm_nodes("0000:00:02.0", 0, 128, "733\n");
    add_drm_nodes("0000:00:03.0", 1, 129, "1291\n");

    /* 1. Mock backend: verified automatic variable-frequency paired cycles witness. */
    mock_backend *m0 = calloc(1, sizeof *m0);
    assert(m0 != NULL);
    m0->base.ops = &MOCK_OPS;
    m0->gpu_timed = true;
    m0->has_identity = true;
    m0->identity = (umber_device_identity){
        .generation = 1,
        .kind = UMBER_DEVICE_DISCRETE_GPU,
        .flags = UMBER_DEVICE_ID_DRM_PRIMARY,
        .drm_primary_major = 226,
        .drm_primary_minor = 0,
    };
    umber *g0 = umber_open(&m0->base, NULL, 0, why, sizeof why);
    umber_target *t0 = umber_offscreen_target(&m0->base, 64, 64, why, sizeof why);
    assert(g0 != NULL && t0 != NULL);
    m0->watch_target = t0;
    const char *auto_clk_path = "/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz";
    write_small_text(auto_clk_path, "1000\n");
    m0->clock_script_path = auto_clk_path;
    m0->clock_step = 0;
    const char *var_clks[6] = {"1000\n", "200\n", "1600\n", "100\n", "100\n", "300\n"};
    memcpy(m0->clock_script, var_clks, sizeof var_clks);
    umber_autopsy_options mopts = {
        .rounds = 3, .warmup = 0, .warmup_disabled = true, .seed = 3, .no_primitives = true, .no_elements = true};
    umber_autopsy_report r = {0};
    assert(umber_autopsy_run(g0, t0, cap, &mopts, &r, why, sizeof why) == 1);
    assert(m0->clock_step == 6);
    assert(r.clock_available && r.paired_cycles && r.scene_cycles_available && r.dvfs_drift);
    assert(fabs(r.gpu_clock_p50_mhz - 900.0) < 1e-6);
    assert(fabs(r.full_gpu_cycles - 100.0) < 1e-6 && fabs(r.scene_gpu_cycles - 76.0) < 1e-6);
    umber_autopsy_free(&r);
    m0->clock_script_path = NULL;
    m0->clock_step = 0;

    /* 1b. Verified automatic clock disappears mid-run -> clock unavailable, timings intact. */
    write_small_text(auto_clk_path, "733\n");
    m0->watch_frame_calls = 0;
    m0->unlink_path = auto_clk_path;
    m0->unlink_at_frame = 3;
    mopts.seed = 7;
    assert(umber_autopsy_run(g0, t0, cap, &mopts, &r, why, sizeof why) == 1);
    assert_clock_unavailable(&r, true);
    assert(r.full.gpu.p50_ns > 0.0);
    umber_autopsy_free(&r);

    /* 2. Interleaved 2 separate mock owners: slot 0 mutates identity inside finish (between timing and clk_post);
     * slot 0 invalidates clock/cycles/drift while keeping timings, slot 1 stays 1291 MHz with exact cycles. */
    write_small_text("/sys/devices/pci0000:00/0000:00:02.0/drm/card0/gt_act_freq_mhz", "733\n");
    mock_backend *m1 = calloc(1, sizeof *m1);
    assert(m1 != NULL);
    m1->base.ops = &MOCK_OPS;
    m1->gpu_timed = true;
    m1->has_identity = true;
    m1->identity = (umber_device_identity){
        .generation = 1,
        .kind = UMBER_DEVICE_DISCRETE_GPU,
        .flags = UMBER_DEVICE_ID_DRM_PRIMARY,
        .drm_primary_major = 226,
        .drm_primary_minor = 1,
    };
    umber *g1 = umber_open(&m1->base, NULL, 0, why, sizeof why);
    umber_target *t1 = umber_offscreen_target(&m1->base, 64, 64, why, sizeof why);
    assert(g1 != NULL && t1 != NULL);
    m0->watch_frame_calls = 0;
    m0->watch_finish_calls = 0;
    m0->mutate_on_finish = true;
    m0->mutate_at_finish = 3;
    m0->mutated_identity = (umber_device_identity){
        .generation = 2,
        .kind = UMBER_DEVICE_DISCRETE_GPU,
        .flags = UMBER_DEVICE_ID_DRM_PRIMARY,
        .drm_primary_major = 226,
        .drm_primary_minor = 1,
    };
    umber_autopsy_slot mslots[2] = {
        {.core = g0, .target = t0, .options = mopts},
        {.core = g1, .target = t1, .options = mopts},
    };
    umber_autopsy_report mreps[2] = {0};
    assert(umber_autopsy_run_interleaved(mslots, 2, cap, mreps, why, sizeof why) == 1);
    assert(!m0->mutate_on_finish);
    assert_clock_unavailable(&mreps[0], true);
    assert(mreps[0].full.gpu.p50_ns > 0.0);
    assert_clock_mhz_and_cycles(&mreps[1], 1291.0);
    umber_autopsy_free(&mreps[0]);
    umber_autopsy_free(&mreps[1]);

    /* 3. Timestamp absence (gpu_timed = false): verified auto and explicit keep MHz, cycles null/0, CPU valid. */
    m1->gpu_timed = false;
    assert(umber_autopsy_run(g1, t1, cap, &mopts, &r, why, sizeof why) == 1);
    assert(!r.gpu_available && r.full.cpu.p50_ns > 0.0);
    assert(r.clock_available && !r.paired_cycles && !r.scene_cycles_available);
    assert(fabs(r.gpu_clock_p50_mhz - 1291.0) < 1e-6 && r.full_gpu_cycles == 0.0 && r.scene_gpu_cycles == 0.0);
    umber_autopsy_free(&r);

    char opt_clk[512];
    snprintf(opt_clk, sizeof opt_clk, "%s/clk_notime.txt", dir);
    write_small_text(opt_clk, "551000000\n");
    umber_autopsy_options exp_notime = mopts;
    exp_notime.gpu_clock_path = opt_clk;
    m1->has_identity = false;
    assert(umber_autopsy_run(g1, t1, cap, &exp_notime, &r, why, sizeof why) == 1);
    assert(!r.gpu_available && r.full.cpu.p50_ns > 0.0);
    assert(r.clock_available && !r.paired_cycles && !r.scene_cycles_available);
    assert(fabs(r.gpu_clock_p50_mhz - 551.0) < 1e-6 && r.full_gpu_cycles == 0.0 && r.scene_gpu_cycles == 0.0);
    umber_autopsy_free(&r);

    umber_target_close(t0);
    umber_close(g0);
    umber_backend_close(&m0->base);
    umber_target_close(t1);
    umber_close(g1);
    umber_backend_close(&m1->base);

#if TEST_HAVE_VK_DRM || TEST_HAVE_VK_PCI
    /* 4. Real Vulkan device recovery over lavapipe:
     * 4a. Pre-draw recovery during warmup (Device A 733 -> Device B 1291): cannot retain retired 733 MHz. */
    vk_clock_inject_cfg dev_a = make_vk_endpoint_cfg(false, false, 0);
    vk_clock_inject_cfg dev_b = make_vk_endpoint_cfg(true, false, 0);
    vk_clock_inject_cfg dev_cpu = {.active = true, .device_type = VK_PHYSICAL_DEVICE_TYPE_CPU};

    clk_vk_owner o = open_clk_vk_owner(&dev_a, false, false, 0);
    umber_device_identity id = {0};
    assert(umber_device_info(o.core, &id) == 1 && id.generation == 1);
    g_clk_vk.lost_injected = 0;
    g_clk_vk.has_recovery_cfg = true;
    g_clk_vk.recovery_cfg = dev_b;
    g_clk_vk.lost_after_submits = 2; /* triggers during warmup draw (after umber_prepare) */
    umber_autopsy_options vopts = {.rounds = 3, .warmup = 1, .seed = 7, .no_primitives = true, .no_elements = true};
    assert(umber_autopsy_run(o.core, o.target, cap, &vopts, &r, why, sizeof why) == 1);
    assert(g_clk_vk.lost_injected == 1);
    assert(umber_device_info(o.core, &id) == 1 && id.generation == 2);
    assert_clock_mhz_and_cycles(&r, 1291.0);
    umber_autopsy_free(&r);
    close_clk_vk_owner(&o);

    /* 4b. Pre-draw recovery during warmup to CPU (cpu_retry): retired 733 MHz is never retained. */
    o = open_clk_vk_owner(&dev_a, false, true, 0);
    g_clk_vk.lost_injected = 0;
    g_clk_vk.has_recovery_cfg = true;
    g_clk_vk.recovery_cfg = dev_cpu;
    g_clk_vk.lost_after_submits = 2;
    assert(umber_autopsy_run(o.core, o.target, cap, &vopts, &r, why, sizeof why) == 1);
    assert(g_clk_vk.lost_injected == 1);
    assert(umber_device_info(o.core, &id) == 1 && id.generation == 2 && id.kind == UMBER_DEVICE_CPU);
    assert_clock_unavailable(&r, true);
    umber_autopsy_free(&r);
    close_clk_vk_owner(&o);

    /* 4c. Mid-measurement recovery (Device A 733 -> Device B 1291 during measured rounds):
     * invalidates clock/cycles/drift for the run while preserving valid timings. */
    o = open_clk_vk_owner(&dev_a, false, false, 0);
    g_clk_vk.lost_injected = 0;
    g_clk_vk.has_recovery_cfg = true;
    g_clk_vk.recovery_cfg = dev_b;
    g_clk_vk.lost_after_submits = 4; /* after prepare (1) + warmup (1) + first round draws */
    assert(umber_autopsy_run(o.core, o.target, cap, &vopts, &r, why, sizeof why) == 1);
    assert(g_clk_vk.lost_injected == 1);
    assert(umber_device_info(o.core, &id) == 1 && id.generation == 2);
    assert_clock_unavailable(&r, true);
    assert(r.full.gpu.p50_ns > 0.0);
    umber_autopsy_free(&r);
    close_clk_vk_owner(&o);

    /* 4d. Mid-measurement same-endpoint recovery (generation 1 -> 2 with identical endpoint IDs):
     * invalidates clock/cycles/drift while preserving GPU/CPU timings. */
    o = open_clk_vk_owner(&dev_a, false, false, 0);
    umber_device_identity before = {0};
    assert(umber_device_info(o.core, &before) == 1 && before.generation == 1);
    g_clk_vk.lost_injected = 0;
    g_clk_vk.has_recovery_cfg = false;
    g_clk_vk.lost_after_submits = 4;
    assert(umber_autopsy_run(o.core, o.target, cap, &vopts, &r, why, sizeof why) == 1);
    assert(g_clk_vk.lost_injected == 1);
    assert(umber_device_info(o.core, &id) == 1 && id.generation == 2 && id.flags == before.flags &&
           id.drm_primary_minor == before.drm_primary_minor && id.pci_device == before.pci_device);
    assert_clock_unavailable(&r, true);
    assert(r.full.gpu.p50_ns > 0.0);
    umber_autopsy_free(&r);
    close_clk_vk_owner(&o);
#endif
    puts("test_clock_device_proof_midrun_and_recovery OK");
}

static void run_clock_device_proof_child(const char *dir) {
    umber_command cmd = {
        .kind = UMBER_FILL, .element = 1, .x = 4, .y = 6, .w = 32, .h = 24, .colour = RGBA(56, 129, 224, 255)};
    umber_frame fr = {.clear = RGBA(17, 34, 51, 255), .commands = &cmd, .count = 1};
    umber_capture cap = {.width = 64, .height = 64, .frames = &fr, .frame_count = 1};
    test_clock_device_proof_positive(&cap);
    test_clock_device_proof_refusals_and_overrides(&cap, dir);
    test_clock_device_proof_ownership_and_parsing(&cap, dir);
    test_clock_device_proof_midrun_and_recovery(&cap, dir);
    puts("test_clock_device_proof OK");
}

static void run_clock_device_proof_sandboxed(const char *self, const char *font, const char *dir, const char *icd) {
    char synth_sys[512], marker[560];
    int n = snprintf(synth_sys, sizeof synth_sys, "%s/clock-sysfs", dir);
    assert(n > 0 && (size_t)n < sizeof synth_sys);
    mk_dir_p(synth_sys);
    snprintf(marker, sizeof marker, "%s/.umber-synthetic-sysfs", synth_sys);
    write_small_text(marker, "synthetic\n");

    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        const char *argv[20];
        int ac = 0;
        argv[ac++] = "bwrap";
        argv[ac++] = "--die-with-parent";
        argv[ac++] = "--dev-bind";
        argv[ac++] = "/";
        argv[ac++] = "/";
        argv[ac++] = "--dev";
        argv[ac++] = "/dev";
        argv[ac++] = "--bind";
        argv[ac++] = synth_sys;
        argv[ac++] = "/sys";
        argv[ac++] = "--";
        argv[ac++] = self;
        argv[ac++] = "--clock-device-proof";
        argv[ac++] = font;
        argv[ac++] = dir;
        if (icd != NULL) {
            argv[ac++] = icd;
        }
        argv[ac] = NULL;
        execvp("bwrap", (char *const *)argv);
        perror("execvp bwrap");
        _exit(127);
    }
    int status = 0;
    assert(waitpid(pid, &status, 0) == pid);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

int main(int argc, char **argv) {
#ifdef UMBER_TEST_WRAP_CALLOC
    if (argc == 2 && strcmp(argv[1], "--test-overflow-oom") == 0) {
        test_overflow_oom_rejection();
        return 0;
    }
#endif
    if ((argc == 4 || argc == 5) && strcmp(argv[1], "--clock-device-proof") == 0) {
        if (argc == 5) {
            void *icd = dlopen(argv[4], RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
            assert(icd != NULL && dlclose(icd) == 0);
        }
        run_clock_device_proof_child(argv[3]);
        return 0;
    }
    if ((argc == 4 || argc == 5) && strcmp(argv[1], "--run-clock-device-proof") == 0) {
        run_clock_device_proof_sandboxed(argv[0], argv[2], argv[3], argc == 5 ? argv[4] : NULL);
        return 0;
    }
    if (argc != 3 && argc != 4) {
        fprintf(stderr, "usage: %s FONT.ttf SCRATCH_DIR [ICD_LIBRARY]\n", argv[0]);
        return 2;
    }
    if (argc == 4) {
        void *icd = dlopen(argv[3], RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
        assert(icd != NULL && dlclose(icd) == 0);
    }
    run_clock_device_proof_sandboxed(argv[0], argv[1], argv[2], argc == 4 ? argv[3] : NULL);
    test_capture_roundtrip_and_validation(argv[1], argv[2]);
    test_recording_off_and_pixel_accuracy(argv[1]);
    test_compat_profiles_and_parity(argv[1]);
    test_turn_lens_fallback_pixel_parity();
    test_deterministic_mock_backend();
    test_json_codec_and_diff_presence();
    test_pre_l2_nine_kind_json_compat();
    test_autopsy_ablation_json_and_diff(argv[1]);
    test_interleaved_clock_overdraw_and_untagged(argv[1], argv[2]);
    test_paired_cycles_and_long_clock_path(argv[2]);
    test_overflow_pass_attribution_vulkan();
    test_v3_capture_roundtrip_and_negative(argv[1], argv[2]);
    test_material_ablation_rewrite_and_turns();
    test_material_filter_scope_and_rim_cardinality();
    test_material_sentinel_element_limit();
    test_material_sentinel_lens_row_overflow();
    test_material_sentinel_probe_replan_and_overflow();
    test_material_bytes_json_and_vulkan(argv[1]);
    test_optimizer_ablation_and_pixel_parity(argv[1]);
    test_p2b_compact_capture_replay_parity(argv[1], argv[2]);
    test_v4_capture_screen_space_and_parity(argv[1], argv[2]);
    test_face_blob_deduplication(argv[1], argv[2]);
    puts("test_autopsy OK");
    return 0;
}
